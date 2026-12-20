#pragma once
#include <bits/stdc++.h>

// 任意の負の対数密度から最良候補を探索し、固定したMH遷移で標本を得る。
// C++20、単スレッド。評価は有限doubleまたは+inf。NaN/-infは禁止。
// 有限項の和・温度計算などの中間値もdoubleに収まる範囲で使い、fast-mathは指定しない。
// 状態はコピー可能、形・次元は固定。同じ状態・目的関数では評価値を固定する。
// 通常はmake_numeric_session / make_sessionでモデルと提案を所有させる。
// 観測モデルでは各行の重みを自動で掛ける。独自のlossも重みを掛けずにその行の損失を返す。
// priorでは各 *_loss(候補値, 中心や確率, ...) を必要な変数分だけ足す。観測行は不要。
// 下位APIを直接使う場合だけ、共有データ変更後のrefresh等を利用側で管理する。
struct McmcState {
    std::vector<double> real;
    std::vector<std::int64_t> discrete;

    // 実数と整数を先頭20要素ずつ表示する。O(1)
    friend std::ostream& operator<<(std::ostream& out, const McmcState& s) {
        out << "McmcState{real=";
        debug_value(out, s.real);
        out << ", discrete=";
        debug_value(out, s.discrete);
        return out << '}';
    }

private:
    template<class> friend class McmcEstimator;

    // 結果型でも共用する表示処理。配列は各々先頭20要素まで。改行・書式変更は行わない。
    template<class At> static std::ostream& debug_array(std::ostream& out, std::size_t size, At at) {
        out << '[';
        const auto count = std::min<std::size_t>(size, 20);
        for (std::size_t i = 0; i < count; ++i) {
            if (i) out << ", ";
            debug_value(out, at(i));
        }
        if (size > count) out << ", ... (+" << size - count << " more)";
        return out << ']';
    }

    template<class Value> static std::ostream& debug_value(std::ostream& out, const Value& value) {
        if constexpr (requires { out << value; }) out << value;
        else if constexpr (requires { value.size(); value[std::size_t{}]; })
            debug_array(out, value.size(), [&](std::size_t i) -> decltype(auto) { return value[i]; });
        else out << "<unprintable>"; // 独自Stateにoperator<<を要求しない。
        return out;
    }
};

template<class State = McmcState>
class McmcEstimator {
public:
    template<class Model, class Move> class Session;
    using Clock = std::chrono::steady_clock;
    enum class Phase { Search, Warmup, Sample };

    enum class Stop { Budget, NoFiniteState };

    class Rng {
        std::uint64_t state_;
        double spare_ = 0;
        bool has_spare_ = false;
    public:
        // 乱数を初期化する。O(1)
        explicit Rng(std::uint64_t seed = 1) : state_(seed) {}

        // SplitMix64の64bit乱数を返す。O(1)
        std::uint64_t next() {
            auto z = (state_ += 0x9e3779b97f4a7c15ULL);
            z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
            z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
            return z ^ (z >> 31);
        }

        // [0,1)の一様乱数を返す。O(1)
        double uniform() { return static_cast<double>(next() >> 11) * 0x1p-53; }

        // (0,1]の一様乱数の対数を返す。O(1)
        double log_uniform() { return std::log(static_cast<double>((next() >> 11) + 1) * 0x1p-53); }

        // [0,n)の整数を偏りなく返す。期待O(1)。0<n<=2^31-1
        int integer(int n) {
            assert(n > 0);
            const auto bound = static_cast<std::uint64_t>(n);
            const auto threshold = -bound % bound;
            std::uint64_t x;
            do { x = next(); } while (x < threshold);
            return static_cast<int>(x % bound);
        }

        // 標準正規乱数を返す。期待O(1)
        double normal() {
            // 2個ずつ生成するので、前回の残りがあれば先に使う。
            if (has_spare_) {
                has_spare_ = false;
                return spare_;
            }

            // 単位円の内側から点を選び、独立な標準正規乱数に変換する。
            double x, y, radius_squared;
            do {
                x = 2 * uniform() - 1;
                y = 2 * uniform() - 1;
                radius_squared = x * x + y * y;
            } while (radius_squared == 0 || radius_squared >= 1);

            const double factor = std::sqrt(-2 * std::log(radius_squared) / radius_squared);
            spare_ = y * factor;
            has_spare_ = true;
            return x * factor;
        }
    };

    struct Budget {
        Clock::time_point deadline = Clock::time_point::max();
        std::uint64_t remaining_steps = std::numeric_limits<std::uint64_t>::max();

        // マイクロ秒の予算を作る。O(1)。期限はコールバックの強制停止を保証しない
        static Budget for_us(std::int64_t us) {
            assert(us >= 0);
            return {Clock::now() + std::chrono::microseconds(us)};
        }

        // 絶対期限と任意の遷移数上限を指定する。O(1)
        static Budget until(Clock::time_point end, std::uint64_t steps = UINT64_MAX) {
            return {end, steps};
        }

        // 再現可能な完了遷移数の予算を作る。初期評価は遷移数に含めない。O(1)
        static Budget for_steps(std::uint64_t steps) { return {Clock::time_point::max(), steps}; }

        // 時間が残っているか調べる。O(1)
        bool time_left() const { return deadline == Clock::time_point::max() || Clock::now() < deadline; }

        // 新たな計算を始められるか調べる。O(1)
        bool available() const { return remaining_steps != 0 && time_left(); }
    };

    struct Param {
        std::uint64_t seed = 1;
        std::uint64_t sample_stride = 1; // 鎖ごとの完了遷移数で記録する。
        double start_temperature = 1;
        double end_temperature = 0.001;

        // 0なら最初のSearchの予算から決定。分割する場合は共通の総予定を指定する。
        std::uint64_t cooling_steps = 0;
        Clock::time_point cooling_deadline = Clock::time_point::max();
        std::size_t observation_check_interval = 32; // 観測項の時計確認間隔。重い項では1を指定。
        // Session::sampleの準備量。未指定:数値はmax(512,64*可動変数数*鎖数)、全固定は0、独自状態は512*鎖数。
        std::optional<std::uint64_t> warmup_steps = std::nullopt; // 収束の保証ではない。明示した0で準備を省略する。
    };

    struct Report {
        Stop stop = Stop::Budget;
        // termsは処理した項数。観測モデルでは事前項と、重み0も含めて走査した各行を数える。
        std::uint64_t steps = 0, accepted = 0, evaluations = 0, terms = 0, emitted = 0;
        std::int64_t elapsed_us = 0;
        bool synchronized = false, has_estimate = false;

        // 停止理由と実行状況を表示する。O(1)
        friend std::ostream& operator<<(std::ostream& out, const Report& r) {
            return out << "Report{stop=" << (r.stop == Stop::Budget ? "Budget" : "NoFiniteState")
                << ", steps=" << r.steps << ", accepted=" << r.accepted
                << ", evaluations=" << r.evaluations << ", terms=" << r.terms << ", emitted=" << r.emitted
                << ", elapsed_us=" << r.elapsed_us << ", synchronized=" << (r.synchronized ? "true" : "false")
                << ", has_estimate=" << (r.has_estimate ? "true" : "false") << '}';
        }
    };

    struct Best {
        const State* state = nullptr;
        double energy = INFINITY;

        // 最良候補と評価値を表示する。O(状態の出力時間)
        friend std::ostream& operator<<(std::ostream& out, const Best& b) {
            out << "Best{state=";
            if (b.state) McmcState::debug_value(out, *b.state);
            else out << "none";
            return out << ", energy=" << b.energy << '}';
        }
    };

    struct MoveContext {
        Phase phase;
        double temperature;
        std::size_t chain;
        std::span<const State> population;
        std::uint64_t revision;
    };

    struct Domain {
        struct Real {
            double lower, upper, scale;
        };

        // 整数の絶対値・幅は10^9以下を想定。カテゴリも[lower,upper]のID。
        struct Discrete {
            std::int64_t lower, upper;
            bool categorical = false;
        };
        std::vector<Real> real;
        std::vector<Discrete> discrete;
    };

    struct MoveParam {
        bool adapt = true;
        double difference_probability = 0; // Warmup/Sampleだけで使う。3鎖以上が必要。
        bool cauchy = true; // Searchの変更幅に重い裾を持たせる。
        double stretch_probability = 0.3; // Warmup/Sampleの伸縮提案。2鎖以上が必要。
    };

    class NumericMove {
        template<class, class> friend class Session;
        Domain domain_;
        MoveParam param_;
        std::vector<int> active_;
        std::vector<double> scale_;

        struct Counts {
            int attempts = 0;
            int accepts = 0;
        };
        std::vector<Counts> counts_;
        std::uint64_t revision_ = UINT64_MAX;
        int real_count_ = 0, touched_ = -1;
        double last_step_ = 0;
        bool self_ = false;

        struct ChainProgress {
            int next_coordinate = -1;
            int reverse_coordinate = -1;
            double reverse_step = 0;
        };
        std::vector<ChainProgress> chains_;

        double initial_scale(std::size_t k) const {
            if (k < domain_.real.size()) return domain_.real[k].scale;

            const auto& bounds = domain_.discrete[k - domain_.real.size()];
            return std::max(1.0, static_cast<double>(bounds.upper - bounds.lower) * 0.1);
        }

        std::uint64_t warmup_size(std::size_t chains) const {
            return active_.empty() ? 0 : std::max<std::uint64_t>(512, 64 * active_.size() * chains);
        }

        void validate(const State& s) const {
            assert(s.real.size() == domain_.real.size() && s.discrete.size() == domain_.discrete.size());
            for (std::size_t i = 0; i < domain_.real.size() + domain_.discrete.size(); ++i)
                assert(bounded(s, i));
            (void)s;
        }

        bool bounded(const State& s, std::size_t j) const {
            if (j < domain_.real.size()) {
                const auto& bounds = domain_.real[j];
                const double x = s.real[j];
                return std::isfinite(x) && bounds.lower <= x && x <= bounds.upper;
            }
            const auto k = j - domain_.real.size();
            return domain_.discrete[k].lower <= s.discrete[k] && s.discrete[k] <= domain_.discrete[k].upper;
        }

    public:
        static constexpr bool sampling_safe = true;

        // 数値提案を準備する。O(d)。実数scaleは正、固定変数では使用しない
        explicit NumericMove(Domain domain, MoveParam param = {}) : domain_(std::move(domain)), param_(param) {
            assert(param.difference_probability >= 0 && param.stretch_probability >= 0
                && param.difference_probability + param.stretch_probability <= 1);
            // 可動座標だけを提案対象にし、実数座標を先頭に置く。
            scale_.reserve(domain_.real.size() + domain_.discrete.size());
            for (const auto& bounds : domain_.real) {
                assert(bounds.lower <= bounds.upper && std::isfinite(bounds.scale) && bounds.scale > 0);
                if (bounds.lower != bounds.upper) active_.push_back(static_cast<int>(scale_.size()));
                scale_.push_back(bounds.scale);
            }
            real_count_ = static_cast<int>(active_.size());

            for (const auto& bounds : domain_.discrete) {
                assert(bounds.lower <= bounds.upper && bounds.upper - bounds.lower <= 1000000000);
                if (bounds.lower != bounds.upper) active_.push_back(static_cast<int>(scale_.size()));
                scale_.push_back(initial_scale(scale_.size()));
            }
            if (param_.adapt) counts_.resize(scale_.size());
        }

        // 数値提案を作る。Searchは最適化用、Warmup/Sampleは正しい提案比を返す。座標は償却O(1)、集団操作O(d)、改訂直後O(d+C)
        double operator()(const State& current, State& candidate, Rng& rng, const MoveContext& ctx) {
            assert(candidate.real.size() == domain_.real.size() && candidate.discrete.size() == domain_.discrete.size());
            if (revision_ != ctx.revision) {
                revision_ = ctx.revision;
                chains_.clear();
                std::fill(counts_.begin(), counts_.end(), Counts{});
            }

            self_ = false;
            touched_ = -1;
            last_step_ = 0;
            if (active_.empty()) return -INFINITY; // 全固定なら現状態を記録し、同じ評価を繰り返さない。

            if (chains_.size() <= ctx.chain) chains_.resize(ctx.chain + 1);
            auto& chain = chains_[ctx.chain];
            const int reverse = std::exchange(chain.reverse_coordinate, -1);

            // Searchで棄却された鎖の次の手番に、一度だけ反対方向を試す。
            if (ctx.phase == Phase::Search && reverse >= 0) {
                touched_ = reverse;
                const auto k = static_cast<std::size_t>(reverse);
                if (k < candidate.real.size()) candidate.real[k] += chain.reverse_step;
                else candidate.discrete[k - candidate.real.size()] += static_cast<std::int64_t>(chain.reverse_step);
                return bounded(candidate, k) ? 0 : -INFINITY;
            }

            // 新規の提案方式を選ぶ。集団提案では自分と指定済みの鎖を除く。
            const double kind = rng.uniform();
            const bool population_move = ctx.phase != Phase::Search && real_count_ > 0;
            auto partner_index = [&](int exclude = -1) {
                int partner;
                do {
                    partner = rng.integer(static_cast<int>(ctx.population.size()));
                } while (partner == static_cast<int>(ctx.chain) || partner == exclude);
                return partner;
            };

            // 他の1鎖を中心に伸縮し、動かす実数の次元数で提案比を補正する。
            if (population_move && ctx.population.size() >= 2 && kind < param_.stretch_probability) {
                const auto& other = ctx.population[partner_index()].real;
                const double u = 1 + rng.uniform();
                const double stretch = u * u / 2; // 密度は1/sqrt(stretch)に比例し、範囲は[1/2, 2)。
                for (int k = 0; k < real_count_; ++k) {
                    const auto j = static_cast<std::size_t>(active_[static_cast<std::size_t>(k)]);
                    const double partner = other[j];
                    candidate.real[j] = partner + stretch * (candidate.real[j] - partner);
                    if (!bounded(candidate, j)) return -INFINITY;
                }
                return (real_count_ - 1) * std::log(stretch);
            }

            // 他の2鎖を順序付きで対称に選ぶ。対象鎖を含めず1鎖ずつ更新する。
            if (population_move && ctx.population.size() >= 3
                && kind < param_.stretch_probability + param_.difference_probability) {
                const int first = partner_index();
                const int second = partner_index(first);
                const double gamma = 2.38 / std::sqrt(2.0 * real_count_);

                for (int k = 0; k < real_count_; ++k) {
                    const auto j = static_cast<std::size_t>(active_[static_cast<std::size_t>(k)]);
                    const double difference = ctx.population[first].real[j] - ctx.population[second].real[j];
                    candidate.real[j] += gamma * difference + 0.001 * scale_[j] * rng.normal();
                    if (!bounded(candidate, j)) return -INFINITY;
                }
                return 0;
            }

            // 離散だけの探索は、二値変数の反転が毎周同じ順に繰り返されるのを防ぐ。
            const int size = static_cast<int>(active_.size());
            int coordinate;
            if (real_count_ == 0 && ctx.phase == Phase::Search) {
                coordinate = rng.integer(size);
            } else {
                // 鎖ごとに可動座標を一巡する。実数があるときは最初の位置だけ無作為に選ぶ。
                if (chain.next_coordinate < 0) chain.next_coordinate = real_count_ == 0 ? 0 : rng.integer(size);
                coordinate = chain.next_coordinate;
                if (++chain.next_coordinate == size) chain.next_coordinate = 0;
            }

            // 探索時に限り、正規乱数の比を使って大きな移動も試せるようにする。
            touched_ = active_[static_cast<std::size_t>(coordinate)];
            const auto k = static_cast<std::size_t>(touched_);
            auto step = [&] {
                double factor = 1;
                if (param_.cauchy && ctx.phase == Phase::Search) {
                    factor /= std::max(1e-100, std::abs(rng.normal()));
                }
                last_step_ = scale_[k] * factor * rng.normal();
                return last_step_;
            };

            if (k < candidate.real.size()) {
                auto& value = candidate.real[k];
                value += step();
                if (bounded(candidate, k)) return 0;
                if (ctx.phase == Phase::Search || !std::isfinite(value)) return -INFINITY;

                // 準備・採取時は境界で反射する。両端が有限なら幅の2倍もdoubleに収まること。
                const auto& bounds = domain_.real[k];
                if (std::isfinite(bounds.lower) && std::isfinite(bounds.upper)) {
                    const double width = bounds.upper - bounds.lower;
                    const double offset = std::fmod(value - bounds.lower, 2 * width);
                    const double position = offset < 0 ? offset + 2 * width : offset;
                    value = bounds.lower + width - std::abs(position - width);
                } else if (value < bounds.lower) {
                    value = 2 * bounds.lower - value;
                } else {
                    value = 2 * bounds.upper - value;
                }
            } else {
                const auto i = k - candidate.real.size();
                const auto& bounds = domain_.discrete[i];
                if (bounds.categorical) {
                    // 原則は別のIDへ移す。準備・採取時には同じIDを選ぶ確率も残す。
                    touched_ = -1;
                    if (ctx.phase == Phase::Search || rng.uniform() < 0.9) {
                        const auto value = bounds.lower + rng.integer(static_cast<int>(bounds.upper - bounds.lower));
                        candidate.discrete[i] = value + (value >= candidate.discrete[i]);
                    } else {
                        const int count = static_cast<int>(bounds.upper - bounds.lower + 1);
                        candidate.discrete[i] = bounds.lower + rng.integer(count);
                    }
                    return candidate.discrete[i] == current.discrete[i] ? -INFINITY : 0;
                }

                // 整数の移動量は丸め、0になる試行の90%を±1へ変える。
                const double change = step();
                if (std::abs(change) > 2e9) {
                    last_step_ = 0;
                    return -INFINITY;
                }
                last_step_ = static_cast<double>(std::llround(change));
                if (last_step_ == 0 && rng.uniform() < 0.9) last_step_ = std::copysign(1.0, change);
                self_ = last_step_ == 0;
                if (self_) return -INFINITY;
                candidate.discrete[i] += static_cast<std::int64_t>(last_step_);
            }
            return bounded(candidate, k) ? 0 : -INFINITY;
        }

        // 完了した試行を記録し、座標尺度を調整する。Sampleでは適応しない。O(1)
        void feedback(bool accepted, const MoveContext& ctx) {
            // 整数の自己遷移は評価を省くが、尺度適応では元通り受理として数える。
            if (self_) accepted = true;
            if (ctx.phase == Phase::Search && touched_ >= 0 && !accepted && last_step_ != 0) {
                auto& chain = chains_[ctx.chain];
                chain.reverse_coordinate = touched_;
                chain.reverse_step = -last_step_;
            }
            if (!param_.adapt || ctx.phase == Phase::Sample || touched_ < 0) return;

            // 実数は短い準備でも移動幅を調整できるようにする。整数は丸めがあるため長めに集計する。
            const auto k = static_cast<std::size_t>(touched_);
            auto& count = counts_[k];
            count.accepts += accepted;
            const int interval = k < domain_.real.size() ? 8 : 32;
            if (++count.attempts == interval) {
                const double acceptance_rate = static_cast<double>(count.accepts) / interval;
                scale_[k] *= std::exp(acceptance_rate - 0.44);
                const double base = initial_scale(k);
                scale_[k] = std::clamp(scale_[k], base * 1e-9, base * 1000);
                count = {};
            }
        }
    };

private:
    struct ZeroPrior {
        template<class... A>
        double operator()(const A&...) const { return 0; }
    };

    struct NoContext {};

    struct Progress {
        std::size_t next = 0; // 次に評価する項。0は事前項、1以降は観測。
        double sum = 0;       // nextの直前までの合計
    };

    template<class Function, bool Symmetric>
    class SamplingMove {
        Function function_;
    public:
        static constexpr bool sampling_safe = true;
        explicit SamplingMove(Function function) : function_(std::move(function)) {}

        double operator()(const State& s, State& next, Rng& rng, const MoveContext& ctx) {
            if constexpr (Symmetric) {
                static_assert(std::is_same_v<decltype(function_(s, next, rng, ctx)), bool>);
                return function_(s, next, rng, ctx) ? 0 : -INFINITY;
            } else return function_(s, next, rng, ctx);
        }

        void feedback(bool accepted, const MoveContext& ctx) {
            if constexpr (requires { function_.feedback(accepted, ctx); }) function_.feedback(accepted, ctx);
        }
    };

public:
    // 実数・整数・カテゴリの初期値と範囲を一度に宣言する。追加時O(1)償却
    // 戻り値はreal/discreteそれぞれの添字。カテゴリIDは[0,count)。構造変更にはSessionを再構築する。
    class Parameters {
        State initial_;
        Domain domain_;
    public:
        // 実数を登録する。scaleが0なら有限区間の幅から移動幅を決める。償却O(1)
        std::size_t real(double initial, double lower, double upper, double scale = 0) {
            assert(std::isfinite(initial) && lower <= initial && initial <= upper);
            if (scale == 0) {
                assert(std::isfinite(lower) && std::isfinite(upper));
                scale = lower == upper ? 1 : (upper - lower) * 0.1;
            }
            assert(std::isfinite(scale) && scale > 0);
            initial_.real.push_back(initial);
            domain_.real.push_back({lower, upper, scale});
            return initial_.real.size() - 1;
        }

        // 両端を含む整数を登録し、discreteの添字を返す。償却O(1)
        std::size_t integer(std::int64_t initial, std::int64_t lower, std::int64_t upper) {
            assert(lower <= initial && initial <= upper && upper - lower <= 1000000000);
            initial_.discrete.push_back(initial);
            domain_.discrete.push_back({lower, upper, false});
            return initial_.discrete.size() - 1;
        }

        // 0以上count未満のカテゴリを登録し、discreteの添字を返す。償却O(1)
        std::size_t category(std::int64_t initial, int count) {
            assert(count > 0);
            const auto index = integer(initial, 0, count - 1);
            domain_.discrete.back().categorical = true;
            return index;
        }

        // 登録済みの初期状態を参照する。O(1)
        const State& initial() const { return initial_; }

        // 登録済みの範囲と移動幅を参照する。O(1)
        const Domain& domain() const { return domain_; }
    };

    template<class Input> struct Observation {
        Input input;
        double value;
        double scale = 1; // Gaussian/Huberだけが使用する既知の誤差尺度。

        // 行全体の重み。有限かつ非負。0なら観測モデルはこの行の予測・損失計算を省く。
        double weight = 1;
    };

private:
    // Gaussianは常に二乗項を使う。Huberだけが有限のしきい値を超えたら一次式に切り替える。
    static double scaled_loss(double value, double center, double scale, double log_scale, double threshold = INFINITY) {
        assert(scale > 0 && std::isfinite(scale) && threshold > 0);
        const double z = std::abs((value - center) / scale);
        return (z > threshold ? threshold * (z - 0.5 * threshold) : 0.5 * z * z) + log_scale;
    }

    // ベルヌーイの負の対数確率。確率とロジットは相互変換せず、入力に合う安定な式を使う。
    static double bernoulli_term(double value, double prediction, bool is_logit) {
        assert(value == 0 || value == 1);
        if (is_logit) {
            // 大きな正負のロジットでも指数関数の引数を0以下に保つ。
            const double signed_logit = value == 0 ? prediction : -prediction;
            return std::max(signed_logit, 0.0) + std::log1p(std::exp(-std::abs(signed_logit)));
        }

        // 確率を直接渡す場合は端点を先に処理し、極小の確率でも1との差を丸めない。
        if (prediction == 0 || prediction == 1) return value == prediction ? 0 : INFINITY;
        return value == 0 ? -std::log1p(-prediction) : -std::log(prediction);
    }

    // 観測では件数が固定なので log(件数!) を除く。対数平均は指数化前の値を使う。
    static double poisson_term(double count, double mean, double log_mean) { return mean - count * log_mean; }
    static bool valid_count(double n) { return n >= 0 && std::isfinite(n) && std::floor(n) == n; }
    static constexpr double default_huber_threshold = 1.345;
public:
    // prior・独自損失で使える重みなしの損失関数。第1引数が採点する値。
    // 正規分布の負の対数密度を共通定数を除いて返す。sigma>0。O(1)
    static double gaussian_loss(double value, double center, double sigma = 1) {
        return scaled_loss(value, center, sigma, std::log(sigma));
    }

    // 中心からのずれをHuber損失で評価する。scale>0、thresholdは正の固定値。O(1)
    static double huber_loss(double value, double center, double scale = 1, double threshold = default_huber_threshold) {
        assert(threshold < INFINITY);
        return scaled_loss(value, center, scale, std::log(scale), threshold);
    }

    // 0/1の負の対数確率を返す。pは1になる確率[0,1]。起こり得ない値は+inf。O(1)
    static double bernoulli_loss(auto value, double p) {
        assert(p >= 0 && p <= 1);
        return bernoulli_term(static_cast<double>(value), p, false);
    }

    // 非負整数の負の対数確率を返す。meanは平均件数そのもの。件数が候補ごとに変わるので階乗項も含む。O(1)
    static double poisson_loss(auto count, double mean) {
        const double k = static_cast<double>(count);
        assert(valid_count(k) && mean >= 0 && std::isfinite(mean));
        if (mean == 0) return k == 0 ? 0 : INFINITY;
        return poisson_term(k, mean, std::log(mean)) + std::lgamma(k + 1);
    }

    // 標準損失も独自損失も、直接呼び出すと重みなしの値を返す。重みは観測モデルで適用する。
    struct Gaussian {
        // 1行の正規損失を返す。O(1)
        template<class O> double operator()(const State&, const O& row, double predicted) const {
            return gaussian_loss(row.value, predicted, row.scale);
        }

        // 予測した平均を返す。O(1)
        static double mean(double predicted) { return predicted; }
    };

    struct Huber {
        double threshold = default_huber_threshold; // 推定する場合は正規化定数も独自損失に含める。
        // 1行のHuber損失を返す。O(1)
        template<class O> double operator()(const State&, const O& row, double predicted) const {
            return huber_loss(row.value, predicted, row.scale, threshold);
        }

        // 予測した平均を返す。O(1)
        static double mean(double predicted) { return predicted; }
    };

    struct BernoulliLogit {
        // 予測ロジットから1行のベルヌーイ損失を返す。O(1)
        template<class O> double operator()(const State&, const O& row, double logit) const {
            assert(std::isfinite(logit));
            return bernoulli_term(row.value, logit, true);
        }

        // ロジットを成功確率に変換する。O(1)
        static double mean(double logit) {
            const double exponential = std::exp(-std::abs(logit));
            return logit >= 0 ? 1 / (1 + exponential) : exponential / (1 + exponential);
        }
    };

    struct PoissonLogMean {
        // 予測した対数平均から1行のポアソン損失を定数項を除いて返す。O(1)
        template<class O> double operator()(const State&, const O& row, double log_mean) const {
            assert(valid_count(row.value));
            assert(std::isfinite(log_mean));
            return poisson_term(row.value, mean(log_mean), log_mean);
        }

        // 対数平均を平均件数に変換する。O(1)
        static double mean(double log_mean) { return std::exp(log_mean); }
    };

    template<class Observation, class Predict, class Loss, class Prior, class Context = NoContext>
    class ObservationModel {
        friend class McmcEstimator;
        template<class, class> friend class Session;
        using ObservationTag = void;
        std::vector<Observation> data_;
        Predict predict_;
        Loss loss_;
        Prior prior_;
        [[no_unique_address]] Context context_;

        // GaussianとHuberだけが観測ごとに {尺度, 尺度の対数} を持つ。初期値0は未計算を表す。
        static constexpr bool cache_scale = std::is_same_v<Loss, Gaussian> || std::is_same_v<Loss, Huber>;
        [[no_unique_address]] std::conditional_t<cache_scale, std::vector<std::array<double, 2>>, NoContext> log_scales_;

        template<class Self, class Input>
        static decltype(auto) predict(Self& self, const Input& input, const State& state) {
            if constexpr (std::is_same_v<Context, NoContext>) return self.predict_(input, state);
            else return self.predict_(self.context_, input, state);
        }

        // 0番は事前項、1番以降は観測。全評価・時間分割・追加分の評価で同じ順序を使う。
        Progress add_terms(const State& state, Progress progress, std::size_t end) {
            // 初回のみ事前項を加える。継続時は保存していた部分和から再開する。
            if (progress.next == 0) {
                if constexpr (std::is_same_v<Context, NoContext>) progress.sum = prior_(state);
                else progress.sum = prior_(context_, state);
                progress.next = 1;
            }
            check_energy(progress.sum);
            if (progress.sum >= INFINITY) return progress;

            // 事前項を除いた件数だけ確保する。時間分割時は評価する範囲まで段階的に伸ばす。
            if constexpr (cache_scale) {
                if (log_scales_.size() < end - 1) log_scales_.resize(end - 1);
            }

            while (progress.next < end) {
                // 観測の添字は項番号より1小さい。重み0も処理済みにし、予測と損失計算を省く。
                const auto index = progress.next++ - 1;
                const auto& row = data_[index];
                double weight = 1;
                if constexpr (requires { row.weight; }) {
                    weight = static_cast<double>(row.weight);
                    assert(weight >= 0 && std::isfinite(weight));
                    if (weight <= 0) continue;
                }

                double row_loss;
                if constexpr (cache_scale) {
                    const double predicted = predict(*this, row.input, state);
                    double threshold = INFINITY;
                    if constexpr (std::is_same_v<Loss, Huber>) {
                        threshold = loss_.threshold;
                        assert(threshold < INFINITY);
                    }

                    // 観測の入れ替えや参照先の変更にも対応するため、添字だけでなく尺度も照合する。
                    const double scale = row.scale;
                    auto& cached = log_scales_[index];
                    if (cached[0] != scale) cached = {scale, std::log(scale)};
                    row_loss = scaled_loss(row.value, predicted, scale, cached[1], threshold);
                } else {
                    row_loss = static_cast<double>(loss_(state, row, predict(*this, row.input, state)));
                }

                // 重みは独自損失でもここで一度だけ掛ける。+infなら残りの項は評価しない。
                progress.sum += weight * row_loss;
                check_energy(progress.sum);
                if (progress.sum >= INFINITY) break;
            }
            return progress;
        }

    public:
        using observation_type = Observation;

        // 独立な観測列と関数を所有する。O(n)、vector移動時はO(1)
        ObservationModel(std::vector<Observation> data, Predict predictor, Loss loss, Prior prior, Context context = {})
            : data_(std::move(data)), predict_(std::move(predictor)), loss_(std::move(loss)),
              prior_(std::move(prior)), context_(std::move(context)) {}

        // 事前項と重み付き観測損失の合計を返す。O(事前項の計算 + 観測数 + 重みが正の行の予測・損失計算)
        double operator()(const State& state) {
            return add_terms(state, {}, data_.size() + 1).sum;
        }

        // 観測件数を返す。O(1)
        std::size_t size() const { return data_.size(); }

        // 観測の読み取り専用ビューを返す。更新まで有効。O(1)
        std::span<const Observation> observations() const { return data_; }

        // モデルを変更せずに生の予測値を返す。O(予測時間)
        template<class Input>
        decltype(auto) prediction(const Input& input, const State& state) const {
            return predict(*this, input, state);
        }

        // 損失関数がmeanを提供する場合に変換後の平均を返す。O(予測時間 + 変換時間)
        template<class Input>
        auto mean_prediction(const Input& input, const State& state) const
            requires requires { loss_.mean(prediction(input, state)); }
        {
            return loss_.mean(prediction(input, state));
        }

        // 所有Contextを編集する。Session利用時はupdate_model内でのみ変更する。O(1)
        Context& context() { return context_; }

        // 所有Contextを読み取る。O(1)
        const Context& context() const { return context_; }
    };

    // 数値提案の補助を作る。O(d)
    static NumericMove make_numeric_move(Domain domain, MoveParam param = {}) {
        return NumericMove(std::move(domain), param);
    }

    // 目的関数は prior(state) + 各行の weight * loss(state, row, predicted) の合計。観測数では割らない。
    // 独自の観測型にweightがなければ1。0ならpredictとlossを呼ばない。priorには掛けない。
    // 独自損失でもrow.weightは掛けず、例えば std::abs(row.value - predicted) を返す。
    // 独立観測の評価関数を合成する。O(n)、観測vectorの移動時はO(1)
    template<class O, class P, class L = Gaussian, class R = ZeroPrior>
    static auto make_observation_model(std::vector<O> data, P predict, L loss = {}, R prior = {}) {
        return ObservationModel<O, P, L, R>(std::move(data), std::move(predict), std::move(loss), std::move(prior));
    }

    // 予測は(context, input, state)、事前項は(context, state)。損失の扱いはmake_observation_modelと同じ。
    // Contextも値として所有する観測モデルを作る。O(n)、観測vectorの移動時はO(1)
    template<class O, class C, class P, class L = Gaussian, class R = ZeroPrior>
    static auto make_context_model(std::vector<O> data, C context, P predict, L loss = {}, R prior = {}) {
        return ObservationModel<O, P, L, R, C>(std::move(data), std::move(predict), std::move(loss),
                                              std::move(prior), std::move(context));
    }

    // 対称性は利用側が保証する。関数はboolを返す(true:候補を評価、false:棄却)。
    // 独自提案のfeedback等はSample中に提案分布を適応させないこと。
    // 対称提案を採取に使える形に包む。O(提案の移動構築)
    template<class F> static auto symmetric_move(F move) { return SamplingMove<F, true>(std::move(move)); }

    // 関数はlog(q(旧|新)/q(新|旧))を返す。提案比の正しさは利用側が保証する。
    // 提案比を返す関数を採取に使える形に包む。O(提案の移動構築)
    template<class F> static auto hastings_move(F move) { return SamplingMove<F, false>(std::move(move)); }

    // 初期状態、モデル、提案を所有するセッションを作る。O(初期化と状態検査の合計)
    template<class Model, class Move>
    static auto make_session(std::vector<State> initial, Model model, Move move, Param param = {}) {
        return Session<Model, Move>(std::move(initial), std::move(model), std::move(move), param);
    }

    // chains個の鎖を同じ初期値で開始する。異なる初期値はrestartまたはmake_sessionで指定する。
    // 登録済みの数値パラメータからセッションを作る。O(chains * (d + 1))
    template<class Model>
    static auto make_numeric_session(const Parameters& parameters, Model model, Param param = {},
                                     MoveParam move = {}, std::size_t chains = 1) {
        assert(chains > 0);
        return make_session(std::vector<State>(chains, parameters.initial()), std::move(model),
                            make_numeric_move(parameters.domain(), move), param);
    }

    // 設定と乱数を初期化する。O(1)
    explicit McmcEstimator(Param param = {}) : param_(param), rng_(param.seed) {
        assert(param.sample_stride > 0);
        assert(param.observation_check_interval > 0);
        assert(param.start_temperature > 0 && param.end_temperature > 0);
        assert(std::isfinite(param.start_temperature) && std::isfinite(param.end_temperature));
        log_cooling_ = std::log(param.end_temperature / param.start_temperature);
    }

    // 初期候補をコピー・評価し履歴を消去する。O(C*(d+評価時間))
    template<class Evaluate>
    Report reset(std::span<const State> initial, Evaluate&& evaluate, Budget& budget) {
        const auto start = Clock::now();
        initialize(std::vector<State>(initial.begin(), initial.end()));
        return finish(synchronize(evaluate, budget), start);
    }

    // 目的関数変更後、以前の最良候補を先頭に再評価する。O((C+1)*評価時間)
    template<class Evaluate>
    Report refresh(Evaluate&& evaluate, Budget& budget) {
        const auto start = Clock::now();
        assert(!states_.empty());
        invalidate();
        return finish(synchronize(evaluate, budget), start);
    }

    // 原子的なdeltaで正確な増分を加算。中断後はrunの全評価で残りを補う。O((C+1)*差分時間)
    template<class Delta>
    Report append_energy(Delta&& delta, Budget& budget) {
        const auto start = Clock::now();
        assert(synced() && best_);
        invalidate();
        // 観測モデル型の差分も分割せずに評価する。中断後の全評価に部分和を持ち越さない。
        auto evaluate_delta = [&](const State& s) { return delta(s); };
        return finish(synchronize(evaluate_delta, budget, true), start);
    }

    // 観測を一度だけ追加。空なら履歴を保つ。償却O(batchサイズ+(C+1)*追加評価時間)、必要時は全評価
    template<class Model>
    Report observe(Model& model, std::vector<typename Model::observation_type> batch, Budget& budget) {
        const auto start = Clock::now();
        assert(!states_.empty());
        if (!batch.empty()) append_rows(model, batch);
        return finish(synchronize(model, budget), start);
    }

    // 観測を置換し全再評価する。O(n+C*評価時間)
    template<class Model>
    Report replace_observations(Model& model, std::vector<typename Model::observation_type> data, Budget& budget) {
        const auto start = Clock::now();
        assert(!states_.empty());
        model.data_ = std::move(data);
        invalidate();
        return finish(synchronize(model, budget), start);
    }

    // 現行の目的関数で評価済みの最良候補を返す。次の実行・更新まで有効。O(1)
    Best best() const { return {best_ ? &*best_ : nullptr, best_energy_}; }

    // 現状態・現在の評価値は読み取り専用。提案の変更は第2引数の候補にだけ書き込む。
    // 指定区間を継続実行する。O(m*(状態コピー+提案+評価)+出力)。未完了時は同じモデル・提案を再度渡す
    template<class Evaluate, class Propose, class Emit>
    Report run(Phase phase, Evaluate&& evaluate, Propose&& propose, Budget& budget, Emit&& emit) {
        const auto start = Clock::now();
        assert(!states_.empty());
        auto report = synchronize(evaluate, budget);

        // 実行しないモード変更で未完了の試行・出力を捨てない。
        if (!synced() || !best_) return finish(report, start);
        if (phase_ != phase) {
            if (!budget.available()) return finish(report, start);
            phase_ = phase;
            trial_pending_ = false;
            pending_emit_.reset();
            if (phase == Phase::Sample) samples_.assign(states_.size(), 0);

            // 分割して実行しても、冷却の開始時刻と予定は最初の探索で決めたものを保つ。
            if (phase == Phase::Search && !search_started_) {
                search_started_ = true;
                search_start_ = start;
                search_end_ = param_.cooling_deadline;
                search_steps_ = param_.cooling_steps;
                if (search_end_ == Clock::time_point::max() && search_steps_ == 0) {
                    search_end_ = budget.deadline;
                    search_steps_ = budget.remaining_steps;
                }
            }
        }

        // 時間切れで未出力の標本は次の呼び出しの先頭で出す。
        auto emit_pending_sample = [&] {
            if (pending_emit_ && budget.time_left()) {
                const auto chain = *pending_emit_;
                emit(std::as_const(states_[chain]), std::as_const(energy_[chain]), static_cast<int>(chain));
                pending_emit_.reset();
                ++report.emitted;
            }
        };
        emit_pending_sample();

        while (!pending_emit_ && budget.available()) {
            const auto chain = next_chain_;

            // 評価が中断されたときは候補・温度・採否判定用の乱数をそのまま使う。
            if (!trial_pending_) {
                trial_ = states_[chain];
                trial_temperature_ = phase == Phase::Search ? temperature() : 1;
                const MoveContext ctx{phase, trial_temperature_, chain, states_, revision_};
                trial_ratio_ = propose(ctx.population[chain], *trial_, rng_, ctx);
                assert(!std::isnan(trial_ratio_) && trial_ratio_ != INFINITY);

                trial_log_u_ = rng_.log_uniform();
                progress_ = {};
                trial_pending_ = true;
            }

            // 提案側で棄却が確定した場合は、目的関数の評価を省く。
            bool accepted = false;
            if (trial_ratio_ != -INFINITY) {
                // candidateがあれば差分から候補の評価値を求める。共有状態やキャッシュの採用更新は行わない。
                const auto& current = states_[chain];
                const double current_energy = energy_[chain];
                if constexpr (requires (const State& next) { evaluate.candidate(current, next, current_energy); }) {
                    auto evaluate_candidate = [&](const State& next) {
                        return evaluate.candidate(current, next, current_energy);
                    };
                    if (!evaluate_some(evaluate_candidate, *trial_, budget, report)) break;
                } else if (!evaluate_some(evaluate, *trial_, budget, report)) {
                    break;
                }

                const double candidate_energy = progress_.sum;
                const double log_alpha = (current_energy - candidate_energy) / trial_temperature_ + trial_ratio_;
                accepted = trial_log_u_ <= log_alpha;
                // 棄却した最良候補も保存する。鎖が移動すれば、その旧状態との対応は切れる。
                if (accepted && best_chain_ == chain) best_chain_ = no_chain;
                update_best(*trial_, candidate_energy, accepted ? chain : no_chain);
                if (accepted) {
                    std::swap(states_[chain], *trial_);
                    energy_[chain] = candidate_energy;
                    ++report.accepted;
                }
            }

            // 棄却も完了した遷移として数える。採取間隔は鎖ごとに管理する。
            const MoveContext ctx{phase, trial_temperature_, chain, states_, revision_};
            if constexpr (requires { propose.feedback(accepted, ctx); }) propose.feedback(accepted, ctx);
            trial_pending_ = false;
            ++report.steps;
            --budget.remaining_steps;
            if (phase == Phase::Search) ++search_done_;
            if (phase == Phase::Sample && ++samples_[chain] == param_.sample_stride) {
                samples_[chain] = 0;
                pending_emit_ = chain;
            }
            if (++next_chain_ == states_.size()) next_chain_ = 0;
            emit_pending_sample();
        }
        return finish(report, start);
    }

    // 出力を収集せずに指定区間を実行する。O(m*(状態コピー+提案+評価))
    template<class Evaluate, class Propose>
    Report run(Phase phase, Evaluate&& evaluate, Propose&& propose, Budget& budget) {
        return run(phase, evaluate, propose, budget, [](const State&, double, int) {});
    }

private:
    Param param_;
    Rng rng_;
    std::vector<State> states_;
    std::vector<double> energy_;
    std::vector<std::uint64_t> samples_;
    std::optional<State> best_, priority_, trial_;
    double best_energy_ = INFINITY, priority_energy_ = INFINITY;
    // 最良候補が鎖に残っている間だけ、再評価をその鎖と共有できる。
    static constexpr std::size_t no_chain = SIZE_MAX;
    std::size_t best_chain_ = no_chain, priority_chain_ = no_chain;
    std::ptrdiff_t sync_pos_ = 0;
    std::size_t append_begin_ = 0; // 0なら事前項から、1以上なら追加行から評価する。
    Progress progress_; // 保持候補の再評価と試行の評価は同時には進まない。
    std::size_t next_chain_ = 0;
    std::optional<std::size_t> pending_emit_;
    std::uint64_t revision_ = 0, search_done_ = 0, search_steps_ = 0;
    std::optional<Phase> phase_;
    bool trial_pending_ = false, search_started_ = false;
    double log_cooling_, trial_temperature_ = 1, trial_ratio_ = 0, trial_log_u_ = 0;
    Clock::time_point search_start_, search_end_;

    void initialize(std::vector<State> initial) {
        assert(!initial.empty());
        states_ = std::move(initial);
        energy_.assign(states_.size(), INFINITY);
        best_.reset();
        priority_.reset();
        trial_.reset();
        next_chain_ = 0;
        rng_ = Rng(param_.seed);
        invalidate();
    }

    static void check_energy(double value) {
        assert(!std::isnan(value) && value != -INFINITY);
        (void)value;
    }

    bool synced() const { return sync_pos_ == static_cast<std::ptrdiff_t>(states_.size()); }

    // best_が空ならbest_energy_は+inf。評価の-inf/NaNは契約外。
    void update_best(const State& state, double energy, std::size_t chain) {
        if (energy < best_energy_) {
            best_ = state;
            best_energy_ = energy;
            best_chain_ = chain;
        }
    }

    void invalidate() {
        // 前回の最良候補があれば、各鎖より先に新しい目的関数で評価する。
        if (best_) {
            priority_ = std::move(best_);
            priority_energy_ = best_energy_;
            priority_chain_ = best_chain_;
        }
        best_.reset();
        best_energy_ = INFINITY;
        best_chain_ = no_chain;
        sync_pos_ = priority_ ? -1 : 0;
        append_begin_ = 0;

        // 旧モデルでの未完了の試行、未出力の標本、冷却の進捗は持ち越さない。
        progress_ = {};
        trial_pending_ = false;
        pending_emit_.reset();
        search_started_ = false;
        search_done_ = 0;
        phase_.reset();
        ++revision_;
    }

    template<class Model>
    void append_rows(Model& model, std::vector<typename Model::observation_type>& batch) {
        auto& rows = model.data_;
        const auto first_added_term = rows.size() + 1; // 先頭の事前項も数える。
        if (rows.empty()) {
            rows = std::move(batch);
        } else {
            rows.insert(rows.end(), std::make_move_iterator(batch.begin()), std::make_move_iterator(batch.end()));
        }

        // 同期途中で有限候補が未確定なら、部分和はそのまま新しい末尾まで延長できる。
        const bool ready = synced();
        if (!ready && !best_) {
            ++revision_;
            return;
        }

        // 同期済みで有限候補があれば各鎖の評価値を使い回し、追加分だけを評価する。
        invalidate();
        if (ready && priority_) append_begin_ = first_added_term;
    }

    template<class Evaluate>
    bool evaluate_some(Evaluate& evaluate, const State& state, Budget& budget, Report& report) {
        if (!budget.available()) return false;

        if constexpr (requires { typename std::remove_cvref_t<Evaluate>::ObservationTag; }) {
            // 一定数の項ごとに予算を確認し、中断時は次の項と部分和を残す。
            const auto end = evaluate.size() + 1;
            for (;;) {
                const auto first = progress_.next;
                const auto count = std::min(param_.observation_check_interval, end - first);
                progress_ = evaluate.add_terms(state, progress_, first + count);
                report.terms += progress_.next - first;

                if (progress_.next == end || progress_.sum >= INFINITY) break;
                if (!budget.available()) return false;
            }
        } else {
            // 汎用の評価関数は呼び出し単位で数え、途中では中断しない。
            progress_.sum = evaluate(state);
            ++report.terms;
            check_energy(progress_.sum);
        }
        ++report.evaluations;
        return true;
    }

    template<class Evaluate>
    Report synchronize(Evaluate& evaluate, Budget& budget, bool delta = false) {
        Report report;
        if (synced()) return report;
        do {
            // sync_pos_ == -1は前回の最良候補。0以降は各鎖の現在の状態を指す。
            const bool is_priority = sync_pos_ < 0;
            const auto chain = is_priority ? priority_chain_ : static_cast<std::size_t>(sync_pos_);
            // 先に評価した最良候補と同じ鎖は処理済み。評価値だけが等しい別の鎖は省かない。
            if (!is_priority && priority_ && chain == priority_chain_) {
                ++sync_pos_;
                continue;
            }
            const State& state = is_priority ? *priority_ : states_[chain];
            const double old_energy = is_priority ? priority_energy_ : energy_[chain];

            // 観測の追加時のみ、既存の合計に続けて新しい観測を加える。
            if (progress_.next == 0 && append_begin_) progress_ = {append_begin_, old_energy};
            if (!evaluate_some(evaluate, state, budget, report)) return report;

            // append_energyが渡す増分は、評価が完了してから元の値に足す。
            double energy = progress_.sum;
            if (delta) {
                assert(std::isfinite(old_energy));
                energy += old_energy;
                check_energy(energy);
            }
            if (chain != no_chain) energy_[chain] = energy;
            update_best(state, energy, chain);
            ++sync_pos_;
            progress_ = {};
        } while (!synced());

        // 新しい制約で無効になった鎖は、評価済みの最良候補から再開する。
        append_begin_ = 0;
        priority_.reset();
        if (best_) {
            for (std::size_t i = 0; i < states_.size(); ++i) {
                if (!std::isfinite(energy_[i])) {
                    states_[i] = *best_;
                    energy_[i] = best_energy_;
                }
            }
        }
        return report;
    }

    double temperature() const {
        // 期限が指定されていれば時間、なければ遷移数で探索の進み具合を測る。
        double fraction = 0;
        if (search_end_ != Clock::time_point::max()) {
            if (search_end_ <= search_start_) return param_.end_temperature;
            const double span = std::chrono::duration<double>(search_end_ - search_start_).count();
            fraction = std::chrono::duration<double>(Clock::now() - search_start_).count() / span;
        } else if (search_steps_ > 0) {
            fraction = static_cast<double>(search_done_) / static_cast<double>(search_steps_);
        }

        // 予定を超えて探索を継続しても終端温度を保つ。
        return param_.start_temperature * std::exp(std::clamp(fraction, 0.0, 1.0) * log_cooling_);
    }

    Report finish(Report report, Clock::time_point start) const {
        report.synchronized = synced();
        report.has_estimate = best_.has_value();
        if (report.synchronized && !report.has_estimate) report.stop = Stop::NoFiniteState;
        report.elapsed_us = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
        return report;
    }
};

// 値所有の通常API。コールバックの参照キャプチャ先まで所有するものではない。
// 更新は即時に登録し、評価は次のsolve/sampleの予算で行う。単スレッド、実行中の再入・更新は禁止。
template<class State>
template<class Model, class Move>
class McmcEstimator<State>::Session {
    McmcEstimator engine_;
    Model model_;
    Move move_;
    std::uint64_t warmup_target_ = 0, warmup_left_ = 0;

    // 採取に使えると明示された提案だけにsampleとsample_eachを公開する。
    static constexpr bool can_sample = requires {
        requires bool(Move::sampling_safe);
    };

    void changed() {
        engine_.invalidate();
        warmup_left_ = warmup_target_;
    }

public:
    struct Result {
        std::optional<State> state; // 今の目的関数で評価済みの最良候補を所有する。未評価ならnullopt。
        double energy = INFINITY;
        Report report;
        std::uint64_t revision = 0;

        // 最良候補、評価値、探索の実行状況を表示する。O(状態の出力時間)
        friend std::ostream& operator<<(std::ostream& out, const Result& r) {
            out << "Result{state=";
            if (r.state) McmcState::debug_value(out, *r.state);
            else out << "none";
            return out << ", energy=" << r.energy << ", report=" << r.report << ", revision=" << r.revision << '}';
        }
    };

    // double / array<double,N> / vector<double>の逐次集計。標本自体は保存しない。
    // varianceはn-1で割った標本分散。平均の推定誤差や独立標本数ではない。
    template<class Value> class Moments {
        std::uint64_t count_ = 0;
        std::optional<Value> mean_, m2_;
        static std::size_t size(const Value& value) {
            if constexpr (std::is_same_v<Value, double>) {
                (void)value;
                return 1;
            } else {
                static_assert(std::is_same_v<typename Value::value_type, double>);
                return value.size();
            }
        }

        template<class V>
        static decltype(auto) at(V& value, std::size_t i) {
            if constexpr (std::is_same_v<Value, double>) {
                (void)i;
                return (value);
            } else {
                return (value[i]);
            }
        }

    public:
        // 標本を1つ加え、各成分の平均と偏差平方和を更新する。O(成分数)
        void add(const Value& value) {
            if (count_ == 0) {
                // 最初の標本で成分数が決まる。偏差平方和はどの成分も0から始める。
                mean_ = m2_ = value;
                for (std::size_t i = 0; i < size(value); ++i) {
                    assert(std::isfinite(at(value, i)));
                    at(*m2_, i) = 0;
                }
            } else {
                // 平均を更新する前後の差を使い、各標本を保存せずに集計する。
                assert(size(value) == size(*mean_));
                const double reciprocal = 1 / static_cast<double>(count_ + 1);
                for (std::size_t i = 0; i < size(value); ++i) {
                    const double x = at(value, i);
                    const double delta = x - at(*mean_, i);
                    assert(std::isfinite(x));
                    at(*mean_, i) += delta * reciprocal;
                    at(*m2_, i) += delta * (x - at(*mean_, i));
                }
            }
            ++count_;
        }

        // 集計した標本数を返す。O(1)
        std::uint64_t count() const { return count_; }

        // 標本平均を参照する。標本がなければnullopt。O(1)
        const std::optional<Value>& mean() const { return mean_; }

        // 各成分の標本分散を返す。標本が2件未満ならnullopt。O(成分数)
        std::optional<Value> variance() const {
            if (count_ < 2) return std::nullopt;
            auto result = *m2_;
            for (std::size_t i = 0; i < size(result); ++i) {
                at(result, i) /= static_cast<double>(count_ - 1);
            }
            return result;
        }

        // 標本数、平均、分散を表示する。各配列は先頭20要素まで。O(1)
        friend std::ostream& operator<<(std::ostream& out, const Moments& m) {
            out << "Moments{count=" << m.count_ << ", mean=";
            if (m.mean_) McmcState::debug_value(out, *m.mean_);
            else out << "none";
            out << ", variance=";
            if (m.count_ < 2) out << "none";
            else {
                const double divisor = static_cast<double>(m.count_ - 1);
                if constexpr (std::is_same_v<Value, double>) out << *m.m2_ / divisor;
                else McmcState::debug_array(out, size(*m.m2_), [&](std::size_t i) {
                    return at(*m.m2_, i) / divisor;
                });
            }
            return out << '}';
        }
    };

    template<class Value> struct SampleResult {
        Moments<Value> summary;
        Report report;
        std::uint64_t revision = 0, warmup_remaining = 0;

        // 標本の集計と採取の実行状況を表示する。O(1)
        friend std::ostream& operator<<(std::ostream& out, const SampleResult& r) {
            return out << "SampleResult{summary=" << r.summary << ", report=" << r.report
                << ", revision=" << r.revision << ", warmup_remaining=" << r.warmup_remaining << '}';
        }
    };

    // 初期状態を所有する。目的関数の初回評価はsolve/sampleまで実行しない。
    // 初期状態を登録する。O(鎖数 + 状態検査の合計)
    Session(std::vector<State> initial, Model model, Move move, Param param = {})
        : engine_(param), model_(std::move(model)), move_(std::move(move)) {
        restart(std::move(initial));
    }

    // 乱数と探索履歴を初期化する。数値提案の学習済み尺度は保持する。
    // 次元・カテゴリの意味が変わる場合は、モデルと提案を含めてSessionを作り直す。
    // 同じ構造で初期状態・鎖数を変更する。O(鎖数 + 状態検査の合計)
    void restart(std::vector<State> initial) {
        // 提案が状態検査を提供していれば、各鎖の初期値を渡す。
        if constexpr (requires (const State& s) { move_.validate(s); }) {
            for (const auto& state : initial) move_.validate(state);
        }
        engine_.initialize(std::move(initial));

        // 明示設定を優先し、未指定なら提案の種類と鎖数から準備量を決める。
        if (engine_.param_.warmup_steps) {
            warmup_target_ = *engine_.param_.warmup_steps;
        } else if constexpr (requires { std::as_const(move_).warmup_size(engine_.states_.size()); }) {
            warmup_target_ = std::as_const(move_).warmup_size(engine_.states_.size());
        } else {
            warmup_target_ = 512 * engine_.states_.size();
        }
        warmup_left_ = warmup_target_;
    }

    // 所有するモデルを読み取る。O(1)
    const Model& model() const { return model_; }

    // 次の実行・変更まで有効な最良候補のビューを返す。O(1)
    Best best() const { return engine_.best(); }

    // 目的関数や初期状態の変更を識別する番号を返す。O(1)
    std::uint64_t revision() const { return engine_.revision_; }

    // 採取前に残っている準備遷移数を返す。O(1)
    std::uint64_t warmup_remaining() const { return warmup_left_; }

    // コールバックでモデル/所有Contextを編集し、全候補の評価を自動的に無効化する。
    // 観測内の過去の環境は利用側が値または不変IDで保持する。現在Contextへの自動置換は行わない。
    // モデルを編集して再評価を予約する。O(編集時間 + 状態の移動・破棄)
    template<class Edit>
    void update_model(Edit&& edit) {
        edit(model_);
        changed();
    }

    // 観測を追加し、可能なら既存の合計を再利用する。償却O(追加件数 + 状態の移動・破棄)
    template<class M = Model> requires std::is_same_v<M, Model>
    void add_observations(std::vector<typename M::observation_type> batch) {
        if (batch.empty()) return;
        engine_.append_rows(model_, batch);
        warmup_left_ = warmup_target_;
    }

    // 観測をすべて入れ替え、全候補の再評価を予約する。O(旧観測の破棄 + 状態の移動・破棄)
    template<class M = Model> requires std::is_same_v<M, Model>
    void replace_observations(std::vector<typename M::observation_type> data) {
        model_.data_ = std::move(data);
        changed();
    }

    // 末尾のcount件を残す。削除があれば次回に再評価する。O(観測数 + 状態の移動・破棄)
    void retain_last(std::size_t count) requires requires { typename Model::observation_type; } {
        if (count >= model_.data_.size()) return;
        const auto first_kept = model_.data_.end() - static_cast<std::ptrdiff_t>(count);
        model_.data_.erase(model_.data_.begin(), first_kept);
        changed();
    }

    // Budgetは値渡し。同期・探索を同じ期限内で実行する。旧最良候補も現行モデルで再評価する。
    // Reportはこの呼び出しの総計。stepsは完了遷移数で、初期評価/再評価を含めない。
    // 探索を進め、実行状況を返す。O(同期時間 + 遷移数 * 1遷移の費用)
    Report solve_view(Budget budget) {
        auto report = engine_.run(Phase::Search, model_, move_, budget);
        if (report.steps != 0) warmup_left_ = warmup_target_;
        return report;
    }

    // 最良候補のコピーと実行状況を返す。O(solve_viewの時間 + 状態コピー)
    Result solve(Budget budget) {
        const auto start = Clock::now();
        auto report = solve_view(budget);
        Result result{engine_.best_, engine_.best_energy_, report, revision()};
        result.report.elapsed_us = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
        return result;
    }

    // 準備遷移は目的関数ごとに通算し、複数回の小予算でも先に進む。Search実行後は再準備する。
    // emit(state,energy,chain)はSampleの標本だけを受け取る。棄却時も現状態を記録する。
    // 外部に累積する場合、目的関数revisionと予測条件の異なる集計を混ぜないこと。
    // 実行時コールバックはコピー・保存しない。参照先の寿命は呼び出し中だけ必要。
    // 準備を進め、採取した標本をemitに渡す。O(同期時間 + 遷移の総時間 + 出力の総時間)
    template<class Emit> Report sample_each(Budget budget, Emit&& emit) requires(can_sample) {
        if (!warmup_left_) return engine_.run(Phase::Sample, model_, move_, budget, emit);

        // 同じ期限を使い、準備に必要な遷移数だけを先に割り当てる。
        const auto start = Clock::now();
        auto warmup_budget = budget;
        warmup_budget.remaining_steps = std::min(warmup_budget.remaining_steps, warmup_left_);
        const auto warmup_report = engine_.run(Phase::Warmup, model_, move_, warmup_budget);
        warmup_left_ -= warmup_report.steps;
        budget.remaining_steps -= warmup_report.steps;
        if (warmup_left_ || !budget.available()) return warmup_report;

        // 準備完了後の残りの予算で採取する。標本数には準備中の遷移を含めない。
        auto sample_report = engine_.run(Phase::Sample, model_, move_, budget, emit);
        sample_report.steps += warmup_report.steps;
        sample_report.accepted += warmup_report.accepted;
        sample_report.evaluations += warmup_report.evaluations;
        sample_report.terms += warmup_report.terms;
        return engine_.finish(sample_report, start);
    }

    // 集計は呼び出しごとに新規。project(state)はdouble/array/vectorを返す。
    // 非線形予測は状態ごとにprojectで計算する。標本0件ならmean/varianceはnullopt。
    // 標本を変換して平均・分散を集計する。O(sample_eachの時間 + 変換・集計の総時間)
    template<class Project> auto sample(Budget budget, Project&& project) requires(can_sample) {
        using Value = std::remove_cvref_t<std::invoke_result_t<Project&, const State&>>;
        Moments<Value> summary;
        const auto report = sample_each(budget, [&](const State& state, double, int) {
            summary.add(project(state));
        });
        return SampleResult<Value>{std::move(summary), report, revision(), warmup_left_};
    }
};

#if __INCLUDE_LEVEL__ == 0
// 単体コンパイル時だけ実行するテスト。提出コードには含まれない。
struct McmcEstimatorTests {
    using S = McmcEstimator<>;
    int checks = 0;
    void check(bool ok, const char* message) {
        ++checks;
        if (!ok) {
            std::cerr << "FAILED: " << message << '\n';
            std::abort();
        }
    }
    static bool same(const McmcState& a, const McmcState& b) {
        return a.real == b.real && a.discrete == b.discrete;
    }

    struct DebugState {
        int value;
        friend std::ostream& operator<<(std::ostream& out, const DebugState& s) {
            return out << "Custom(" << s.value << ')';
        }
    };

    struct DebugHidden {
        int value;
    };

    struct DebugValues {
        using value_type = double;
        std::vector<double> values;
        static inline int copies = 0, reads = 0;
        explicit DebugValues(std::size_t size, double value) : values(size, value) {}
        DebugValues(const DebugValues& x) : values(x.values) { ++copies; }
        DebugValues& operator=(const DebugValues& x) {
            values = x.values;
            ++copies;
            return *this;
        }

        std::size_t size() const { return values.size(); }
        double& operator[](std::size_t i) {
            ++reads;
            return values[i];
        }

        const double& operator[](std::size_t i) const {
            ++reads;
            return values[i];
        }
    };

    void debug_output() {
        auto text = [](const auto& value) {
            std::ostringstream out;
            out << value;
            return out.str();
        };
        auto has = [&](const auto& value, const char* part) {
            return text(value).find(part) != std::string::npos;
        };
        check(text(McmcState{}) == "McmcState{real=[], discrete=[]}", "print empty state");
        McmcState state{{1.5, -2}, {3, 4}};
        check(text(state) == "McmcState{real=[1.5, -2], discrete=[3, 4]}", "print state fields");
        for (int size : {0, 1, 19, 20, 21, 1000}) {
            McmcState large;
            large.real.resize(size);
            large.discrete.resize(size);
            std::iota(large.real.begin(), large.real.end(), 100.0);
            std::iota(large.discrete.begin(), large.discrete.end(), 200);
            auto output = text(large);
            check((output.find("more") != std::string::npos) == (size > 20), "array truncation boundary");
            check(output.find("120") == std::string::npos && output.find("220") == std::string::npos,
                  "array hides later values");
            check(output.size() < 400, "array output bounded");
            if (size > 20) {
                auto suffix = "... (+" + std::to_string(size - 20) + " more)";
                check(output.find(suffix) != std::string::npos && output.find(suffix, output.find(suffix) + 1) != std::string::npos, "each array has omitted count");
            }
        }
        S::Report report{S::Stop::NoFiniteState, 11, 7, 13, 17, 5, 23, true, false};
        check(text(report) == "Report{stop=NoFiniteState, steps=11, accepted=7, evaluations=13, terms=17, emitted=5, elapsed_us=23, synchronized=true, has_estimate=false}",
              "print all report fields");
        check(has(S::Report{}, "stop=Budget"), "print budget stop");
        check(text(S::Best{&state, -2.5}) == "Best{state=McmcState{real=[1.5, -2], discrete=[3, 4]}, energy=-2.5}",
              "best prints pointee");
        S::Best empty_best;
        check(!empty_best.state && empty_best.energy == INFINITY && has(empty_best, "state=none"), "empty best");
        check(has(S{}.best(), "state=none"), "null best state");
        S::Parameters parameters;
        parameters.real(2, 2, 2);
        auto model = [](const McmcState& s) { return s.real[0] * s.real[0]; };
        auto session = S::make_numeric_session(parameters, model);
        using Session = decltype(session);
        Session::SampleResult<double> empty_sample;
        check(has(empty_sample, "revision=0, warmup_remaining=0}"), "empty sample metadata");
        check(has(session.solve(S::Budget::for_steps(0)), "state=none"), "unsolved result prints none");
        auto result = session.solve(S::Budget::for_steps(3));
        auto saved = result.state;
        const auto revision = session.revision();
        check(has(result, "Result{state=McmcState{real=[2], discrete=[]}, energy=4"),
              "solve result prints candidate");
        check(has(result, "report=Report{") && has(result, (", revision=" + std::to_string(revision) + "}").c_str()), "result metadata");
        check(same(*saved, *result.state) && session.revision() == revision,
              "printing does not change result or session");
        check(has(session.solve_view(S::Budget::for_steps(1)), "steps=1"), "solve_view report stream");
        auto sampled = session.sample(S::Budget::for_steps(3), [](const McmcState& s) { return s.real[0]; });
        check(has(sampled, "SampleResult{summary=Moments{count=3, mean=2, variance=0}"),
              "sample result summary");
        check(has(sampled, "report=Report{") && has(sampled, "warmup_remaining=0}"), "sample result metadata");
        check(has(sampled.summary, "count=3"), "summary stream directly");
        check(has(session.sample_each(S::Budget::for_steps(2), [](const McmcState&, double, int) {}), "emitted=2"),
              "sample_each report stream");
        Session::Moments<double> scalar;
        check(text(scalar) == "Moments{count=0, mean=none, variance=none}", "empty moments");
        scalar.add(1);
        check(text(scalar) == "Moments{count=1, mean=1, variance=none}", "one sample variance absent");
        scalar.add(3);
        check(text(scalar) == "Moments{count=2, mean=2, variance=2}", "sample variance uses n minus one");
        Session::Moments<std::array<double, 2>> pair;
        pair.add({1, 4});
        pair.add({3, 8});
        check(text(pair) == "Moments{count=2, mean=[2, 6], variance=[2, 8]}", "array moments");
        Session::Moments<std::array<double, 0>> empty;
        empty.add({});
        empty.add({});
        check(text(empty) == "Moments{count=2, mean=[], variance=[]}", "zero dimensional moments");
        Session::Moments<std::vector<double>> many;
        many.add(std::vector<double>(21, 1));
        many.add(std::vector<double>(21, 3));
        auto output = text(many);
        auto pos = output.find("... (+1 more)");
        check(pos != std::string::npos && output.find("... (+1 more)", pos + 1) != std::string::npos, "mean and variance truncated independently");
        Session::Moments<DebugValues> counted;
        counted.add(DebugValues(1000, 1));
        counted.add(DebugValues(1000, 3));
        DebugValues::copies = DebugValues::reads = 0;
        (void)text(counted);
        check(DebugValues::copies == 0 && DebugValues::reads == 40,
              "debug summary visits only shown values without copying arrays");
        DebugState custom{7};
        DebugHidden hidden{9};
        check(text(McmcEstimator<DebugState>::Best{&custom, 3}) == "Best{state=Custom(7), energy=3}",
              "custom state stream");
        check(text(McmcEstimator<DebugHidden>::Best{&hidden, 4}) == "Best{state=<unprintable>, energy=4}",
              "unprintable state fallback");
        auto verify_custom = [&]<class T>(T initial) {
            using E = McmcEstimator<T>;
            auto eval = [](const T& s) { return static_cast<double>(s.value); };
            auto move = E::symmetric_move([](const T&, T&, typename E::Rng&, const typename E::MoveContext&) {
                return false;
            });
            auto custom_session = E::make_session(std::vector<T>{initial}, eval, move, {.warmup_steps = 0});
            auto r = custom_session.solve(E::Budget::for_steps(1));
            check(has(r, std::is_same_v<T, DebugState> ? "state=Custom(7)" : "state=<unprintable>"),
                  "custom solve result stream");
            auto samples = custom_session.sample(E::Budget::for_steps(2), [](const T& s) {
                return static_cast<double>(s.value);
            });
            check(has(samples, "count=2"), "custom sample result stream");
        };
        verify_custom(custom);
        verify_custom(hidden);
        std::array<int, 21> array{};
        std::iota(array.begin(), array.end(), 0);
        check(has(McmcEstimator<decltype(array)>::Best{&array, 0}, "19, ... (+1 more)]"),
              "container state fallback uses bounded output");
        std::ostringstream out;
        out << std::fixed << std::setprecision(2) << std::boolalpha;
        auto flags = out.flags();
        auto precision = out.precision();
        const auto locale = out.getloc();
        check(&(out << result << '\n' << sampled << '\n' << report << '\n' << session.best()) == &out,
              "ostream reference and chaining");
        check(out.flags() == flags && out.precision() == precision && out.getloc() == locale,
              "preserve numeric formatting and locale");
        check(out.str().find("energy=4.00") != std::string::npos, "respect caller precision");
        check(text(result).find('\n') == std::string::npos, "no implicit newline");
        auto invalid = S::make_numeric_session(parameters, [](const McmcState&) { return INFINITY; });
        check(has(invalid.solve(S::Budget::for_steps(1)), "stop=NoFiniteState"), "no finite candidate result");
        static_assert(std::is_aggregate_v<McmcState> && std::is_aggregate_v<Session::Result>);
    }

    void rng() {
        S::Rng a(0), b(0);
        for (int i = 0; i < 100; ++i) check(a.next() == b.next(), "rng seed");
        double sum = 0, square = 0;
        std::array<int, 7> hist{};
        for (int i = 0; i < 200000; ++i) {
            const double x = a.normal();
            sum += x;
            square += x * x;
            const double u = a.uniform(), l = a.log_uniform();
            check(u >= 0 && u < 1 && std::isfinite(l) && l <= 0, "rng range");
            ++hist[static_cast<std::size_t>(a.integer(7))];
        }
        check(std::abs(sum / 200000) < 0.012 && std::abs(square / 200000 - 1) < 0.018, "normal moments");
        for (int count : hist) check(std::abs(count - 200000.0 / 7) < 700, "integer uniform");
    }

    void generic_and_asymmetric() {
        using G = McmcEstimator<int>;
        G solver({.seed = 71, .sample_stride = 1});
        std::vector<int> initial{0};
        const double weights[3] {0.1, 0.3, 0.6};
        const double q[3][3] {{0.1, 0.2, 0.7}, {0.6, 0.3, 0.1}, {0.2, 0.5, 0.3}};
        auto energy = [&](const int& x) { return -std::log(weights[x]); };
        auto move = [&](const int& x, int& y, G::Rng& r, const G::MoveContext&) {
            const double u = r.uniform();
            y = u < q[x][0] ? 0 : (u < q[x][0] + q[x][1] ? 1 : 2);
            return std::log(q[y][x] / q[x][y]);
        };
        auto budget = G::Budget::for_steps(400000);
        solver.reset(initial, energy, budget);
        std::array<int, 3> visits{};
        int transitions[3][3] {};
        int previous = 0;
        const auto report = solver.run(G::Phase::Sample, energy, move, budget, [&](const int& x, double e, int index) {
            check(e == energy(x) && index == 0, "generic emit");
            ++visits[static_cast<std::size_t>(x)];
            ++transitions[previous][x];
            previous = x;
        });
        check(report.steps == 400000 && report.emitted == 400000, "sample counts");
        for (int i = 0; i < 3; ++i) {
            check(std::abs(visits[static_cast<std::size_t>(i)] / 400000.0 - weights[i]) < 0.008, "asymmetric stationary mass");
            double row_sum = 0;
            for (int j = 0; j < 3; ++j) if (i != j) {
                const double pij = q[i][j] * std::min(1.0, weights[j] * q[j][i] / (weights[i] * q[i][j]));
                const double pji = q[j][i] * std::min(1.0, weights[i] * q[i][j] / (weights[j] * q[j][i]));
                check(std::abs(weights[i] * pij - weights[j] * pji) < 1e-14, "detailed balance");
                const int total = transitions[i][0] + transitions[i][1] + transitions[i][2];
                check(std::abs(static_cast<double>(transitions[i][j]) / total - pij) < 0.012, "implemented transition matrix");
                row_sum += pij;
            }
            check(row_sum <= 1, "transition row");
        }

        // 棄却した候補でも正確な評価があれば最良候補にできる。
        auto e = [](const int& x) { return static_cast<double>(x * x); };
        auto reject = [](const int&, int& y, G::Rng&, const G::MoveContext&) {
            y = 0;
            return -1000.0;
        };
        initial = {10};
        budget = G::Budget::for_steps(1);
        solver.reset(initial, e, budget);
        int emitted = -1;
        solver.run(G::Phase::Sample, e, reject, budget, [&](const int& x, double, int) { emitted = x; });
        check(*solver.best().state == 0 && emitted == 10, "best differs from chain");
    }

    void standard_losses() {
        using Row = S::Observation<int>;
        const McmcState state{};
        auto close = [&](double a, double b, const char* msg) {
            check(std::abs(a - b) <= 2e-13 * (1 + std::abs(b)), msg);
        };

        // 直接呼んだ損失は重みなし。観測モデルに渡した場合だけ重みが掛かる。
        auto evaluate_row = [&](Row row, double predicted, auto loss) {
            auto predict = [predicted](int, const McmcState&) { return predicted; };
            auto model = S::make_observation_model(std::vector<Row>{row}, predict, loss);
            return model(state);
        };
        S::Gaussian gaussian;
        close(S::gaussian_loss(2, 0), 2, "unit Gaussian");
        close(S::huber_loss(2, 0), 1.345 * (2 - 1.345 / 2), "default Huber");
        for (double s : {2.0, 2.0, 0.25, 1.0, 2.0}) for (double z : {-4., -1.5, -0.5, 0., 1.5, 4.}) {
            const double x = 3 + s * z, a = std::min(std::abs(z), 1.5);
            const double normal = z * z / 2 + std::log(s);
            const double robust = a * a / 2 + 1.5 * (std::abs(z) - a) + std::log(s);
            close(S::gaussian_loss(x, 3, s), normal, "normal prior");
            close(S::huber_loss(x, 3, s, 1.5), robust, "Huber prior");
            for (double w : {0., 0.3, 2.}) {
                const Row row{0, x, s, w};
                close(gaussian(state, row, 3), normal, "raw normal loss");
                close(S::Huber{1.5}(state, row, 3), robust, "raw Huber loss");
                close(evaluate_row(row, 3, gaussian), w * normal, "weighted normal row");
                close(evaluate_row(row, 3, S::Huber{1.5}), w * robust, "weighted Huber row");
            }
        }

        // 1になる確率とロジットの取り違え、極端な確率での丸めを検査する。
        for (int y : {0, 1}) {
            for (double p : {0., 1.}) {
                check(S::bernoulli_loss(y, p) == (p == y ? 0 : INFINITY), "deterministic Bernoulli");
            }
            for (double p : {1e-200, 0.2, 0.5, 0.8, std::nextafter(1., 0.)}) {
                const double expected = y ? -std::log(p) : -std::log1p(-p);
                const double logit = std::log(p / (1 - p));
                close(S::bernoulli_loss(y, p), expected, "Bernoulli prior");
                const Row row{0, double(y), 1, 3};
                close(S::BernoulliLogit{}(state, row, logit), expected, "raw Bernoulli loss");
                close(evaluate_row(row, logit, S::BernoulliLogit{}), 3 * expected, "weighted Bernoulli row");
            }
            for (double z : {-1000., 1000.}) {
                close(S::BernoulliLogit{}(state, Row{0, double(y)}, z), ((z > 0) == (y == 1)) ? 0 : 1000, "extreme logit");
            }
        }
        check(S::bernoulli_loss(0, 1e-200) > 0, "small probability complement");

        // 件数を変えた確率を P(k+1)=P(k)*平均/(k+1) で比較。観測では階乗項が不要。
        check(S::poisson_loss(0, 0) == 0 && S::poisson_loss(1, 0) == INFINITY, "zero Poisson mean");
        for (double mu : {0.1, 1., 2.5, 8.}) {
            double prob = std::exp(-mu);
            for (int k = 0; k <= 30; ++k) {
                close(S::poisson_loss(k, mu), -std::log(prob), "Poisson prior mass");
                const Row row{0, double(k), 1, 0.5};
                const double expected = mu - k * std::log(mu);
                close(S::PoissonLogMean{}(state, row, std::log(mu)), expected, "raw Poisson loss without factorial");
                close(evaluate_row(row, std::log(mu), S::PoissonLogMean{}), 0.5 * expected, "weighted Poisson row");
                prob *= mu / (k + 1);
            }
        }
        check(evaluate_row({0, 2, 1, 0}, 1000, S::PoissonLogMean{}) == 0, "zero weight before exp");
        check(S::PoissonLogMean{}(state, Row{0, 2}, -1000) == 2000, "tiny log mean");
    }

    void observation_scales() {
        using Row = S::Observation<int>;
        const McmcState state;
        auto predict = [](int x, const McmcState&) { return x * 0.25; };

        // 観測ごとに尺度が異なる。更新・再開時も先頭から計算し直した値と比較する。
        auto compare = [&](auto loss) {
            std::vector<Row> rows;
            auto model = S::make_observation_model(rows, predict, loss);
            auto fit = S::make_numeric_session(S::Parameters{}, std::move(model),
                                               {.observation_check_interval = 3});
            std::mt19937 rng(1516);
            for (int turn = 0; turn < 500; ++turn) {
                // 重み0の行は予測も対数も不要。尺度0のままでも評価できる。
                std::vector<Row> batch;
                for (int i = 0; i < 1 + turn % 9; ++i) {
                    const double weight = 0.25 * double(rng() % 9);
                    const double scale = weight == 0 ? 0 : 0.1 + 0.125 * double(rng() % 17);
                    batch.push_back({int(rng() % 21), i * 0.125, scale, weight});
                }

                if (turn % 5 == 0) {
                    rows = batch;
                    fit.replace_observations(batch);
                } else if (turn % 7 == 0) {
                    const auto count = std::min<std::size_t>(rng() % 11, rows.size());
                    rows.erase(rows.begin(), rows.end() - static_cast<std::ptrdiff_t>(count));
                    fit.retain_last(count);
                } else {
                    rows.insert(rows.end(), batch.begin(), batch.end());
                    fit.add_observations(batch);
                }

                double expected = 0;
                for (const Row& row : rows) {
                    if (row.weight != 0) expected += row.weight * loss(state, row, predict(row.input, state));
                }
                fit.solve_view(S::Budget::for_steps(1));
                check(fit.best().energy == expected, "row scales after observation edits");
            }
        };
        compare(S::Gaussian{});
        compare(S::Huber{1.5});

        // 行の添字が同じでも参照先の尺度は変わり得る。コピー後も各モデルで再確認する。
        struct Referenced {
            int input;
            double value;
            double& scale;
        };
        double scale = 1;
        auto model = S::make_observation_model(std::vector<Referenced>{{0, 1, scale}}, predict);
        check(model(state) == 0.5, "referenced scale");
        auto copy = model;
        scale = 0.25;
        check(model(state) == 8 + std::log(scale) && copy(state) == model(state), "changed scale in copy");
    }

    void observation_weights() {
        using G = McmcEstimator<int>;
        using Row = G::Observation<int>;
        const std::vector<Row> rows{{-1, 0, 0, 0}, {1, 7, 1, 0.5}, {2, 1, 1, 3}};
        int predictions = 0, losses = 0, priors = 0;
        auto predict = [&](int input, int state) {
            ++predictions;
            check(input >= 0, "skip zero weight before prediction");
            return input + state;
        };
        auto loss = [&](int, const Row& row, double predicted) {
            ++losses;
            check(row.input >= 0, "skip zero weight before loss");
            return std::abs(row.value - predicted);
        };
        auto prior = [&](int state) {
            ++priors;
            return 5.0 + state;
        };

        // 事前項5、絶対誤差6と1。重みを掛けると5 + 0.5*6 + 3*1 = 11。
        auto model = G::make_observation_model(rows, predict, loss, prior);
        check(model(0) == 11 && predictions == 2 && losses == 2 && priors == 1, "weighted custom loss");
        check(model.size() == 3 && model.observations()[0].weight == 0, "zero weight row is retained");

        // 重み0だけなら事前項が残る。標準損失を使うときも、予測より先に除外する。
        auto ignored = G::make_observation_model(std::vector<Row>{rows.front()}, predict, G::Gaussian{}, prior);
        check(ignored(2) == 7 && predictions == 2 && priors == 2, "zero weight leaves prior only");

        // 独自損失から標準損失を呼んでも二重に掛けない。Context付きモデルでも同じ規則。
        auto nested = [](int state, const Row& row, double predicted) {
            return G::Gaussian{}(state, row, predicted);
        };
        auto contextual = G::make_context_model(rows, 1,
            [&](int offset, int input, int state) { return predict(input + offset, state); },
            nested, [](int offset, int state) { return 2.0 * offset + state; });
        check(contextual(0) == 2 + 0.5 * 12.5 + 3 * 2 && predictions == 4, "weighted context model");

        // 自作の観測型ではweightを省略できる。標準・独自のどちらでも倍率は1。
        struct PlainRow {
            int input;
            double value, scale;
        };
        const std::vector<PlainRow> plain{{1, 5, 1}};
        auto absolute = [](int, const PlainRow& row, double y) { return std::abs(row.value - y); };
        check(G::make_observation_model(plain, predict)(0) == 8, "default Gaussian without weight field");
        check(G::make_observation_model(plain, predict, absolute)(0) == 4, "custom loss without weight field");

        // 最初の有効行の直後で停止。再開時に事前項と既存の観測を重複して足さない。
        G engine({.observation_check_interval = 1});
        auto budget = G::Budget::for_steps(1);
        auto pause = [&](int input, int state) {
            if (input == 1) budget.deadline = G::Clock::now();
            return predict(input, state);
        };
        auto sliced = G::make_observation_model(rows, pause, loss, prior);
        const std::vector<int> initial{0};
        predictions = losses = priors = 0;
        auto report = engine.reset(initial, sliced, budget);
        check(!report.synchronized && report.terms == 3 && predictions == 1, "pause after first active row");
        budget = G::Budget::for_steps(1);
        report = engine.observe(sliced, {{-1, 0, 0, 0}, {4, 0, 1, 2}}, budget);
        check(report.synchronized && report.terms == 3 && engine.best().energy == 19, "resume and append weights");
        check(predictions == 3 && losses == 3 && priors == 1, "no repeated callbacks after resume");
    }

    void prior_and_observations() {
        using Row = S::Observation<int>;

        // 同じ装置の係数・補正・種類・個数を一組として評価する。
        S::Parameters p;
        const auto a = p.real(3, 3, 3), b = p.real(-3, -3, -3);
        const auto type = p.category(1, 2), n = p.integer(3, 3, 3);
        auto prior = [ = ](const McmcState& s) {
            return S::gaussian_loss(s.real[a], 2, 0.5) + S::huber_loss(s.real[b], 0, 1, 1)
                 + S::bernoulli_loss(s.discrete[type], 0.8) + S::poisson_loss(s.discrete[n], 2);
        };
        auto predict = [ = ](int, const McmcState& s) {
            return s.discrete[type] ? std::log(3.) : -std::log(3.);
        };
        auto model = S::make_observation_model(std::vector<Row>{}, predict, S::BernoulliLogit{}, prior);
        auto session = S::make_numeric_session(p, std::move(model));
        auto solve = [&] { return session.solve(S::Budget::for_steps(500)); };

        // 事前確率0.8の種類1は失敗1回でも優勢、2回で種類0が逆転する。
        const double base = 2 + std::log(0.5) + 2.5 + 2 - std::log(8./6);
        for (int failures = 0; failures <= 2; ++failures) {
            if (failures) session.add_observations({{0, 0}});
            const auto best = solve();
            const double m0 = 0.2 * std::pow(0.75, failures), m1 = 0.8 * std::pow(0.25, failures);
            check(best.state && best.state->discrete[type] == (m1>m0), "prior and data select type");
            check(std::abs(best.energy - (base - std::log(std::max(m0, m1)))) < 1e-12, "prior counted once");
            auto sample = session.sample(S::Budget::for_steps(60000), [ = ](const McmcState& s) {
                return static_cast<double>(s.discrete[type]);
            });
            check(sample.summary.mean() && std::abs(*sample.summary.mean() - m1 / (m0 + m1)) < 0.015,
                  "posterior probability after append");
        }
    }

    void gaussian_and_numeric() {
        S::Domain domain{{{-INFINITY, INFINITY, 1}, {-INFINITY, INFINITY, 1}}, {}};
        auto move = S::make_numeric_move(domain, {.adapt = true, .difference_probability = 0.25});
        std::vector<McmcState> initial{{{2, 3}, {}}, {{-2, -3}, {}}, {{1, -1}, {}}, {{-1, 1}, {}}};
        auto eval = [](const McmcState& x) {
            return (x.real[0] * x.real[0] - 1.8 * x.real[0] * x.real[1] + x.real[1] * x.real[1]) / (2 * 0.19);
        };
        S solver({.seed = 124});
        auto budget = S::Budget::for_steps(30000);
        solver.reset(initial, eval, budget);
        solver.run(S::Phase::Warmup, eval, move, budget);
        budget = S::Budget::for_steps(400000);
        double sx = 0, sy = 0, xx = 0, xy = 0;
        solver.run(S::Phase::Sample, eval, move, budget, [&](const McmcState& x, double, int) {
            sx += x.real[0];
            sy += x.real[1];
            xx += x.real[0] * x.real[0];
            xy += x.real[0] * x.real[1];
        });
        check(std::abs(sx / 400000) < 0.07 && std::abs(sy / 400000) < 0.07, "gaussian mean");
        check(std::abs(xx / 400000 - 1) < 0.10 && std::abs(xy / 400000 - 0.9) < 0.10, "gaussian covariance");
        domain = {{{-2, 2, 0.8}, {7, 7, 1}}, {{0, 6, false}, {0, 3, true}, {5, 5, false}}};
        move = S::make_numeric_move(domain, {.adapt = true, .difference_probability = 0.25});
        initial.assign(4, McmcState{{0, 7}, {3, 1, 5}});
        auto mixed = [](const McmcState& x) {
            return x.real[0] * x.real[0] + std::abs(static_cast<double>(x.discrete[0]) - 2);
        };
        budget = S::Budget::for_steps(15000);
        solver.reset(initial, mixed, budget);
        solver.run(S::Phase::Sample, mixed, move, budget, [&](const McmcState& x, double e, int) {
            check(x.real[0] >= -2 && x.real[0] <= 2 && x.real[1] == 7, "real bounds and fixed");
            check(x.discrete[0] >= 0 && x.discrete[0] <= 6 && x.discrete[1] >= 0 && x.discrete[1] <= 3 && x.discrete[2] == 5,
                  "discrete bounds");
            check(e == mixed(x), "mixed energy");
        });
        domain = {{{2, 2, 1}}, {{3, 3, true}}};
        move = S::make_numeric_move(domain);
        initial = {{{2}, {3}}};
        budget = S::Budget::for_steps(23);
        solver.reset(initial, mixed, budget);
        auto report = solver.run(S::Phase::Sample, mixed, move, budget);
        check(report.accepted == 0 && report.emitted == 23 && report.evaluations == 0,
              "all fixed self transitions without reevaluation");
    }

    void continuation() {
        S::Domain domain{{{-8, 8, 2}, {-8, 8, 0.1}}, {}};
        auto eval = [](const McmcState& x) {
            const double a = x.real[0] - 1, b = x.real[1] + 2;
            return a * a + 4 * b * b;
        };
        std::vector<McmcState> initial{{{3, 3}, {}}, {{-3, -3}, {}}};
        S a({.seed = 42, .sample_stride = 3, .cooling_steps = 7000}), b({.seed = 42, .sample_stride = 3, .cooling_steps = 7000});
        auto ma = S::make_numeric_move(domain), mb = S::make_numeric_move(domain);
        auto ba = S::Budget::for_steps(7000), bb = S::Budget::for_steps(1);
        a.reset(initial, eval, ba);
        b.reset(initial, eval, bb);
        a.run(S::Phase::Search, eval, ma, ba);
        for (int i = 0; i < 100; ++i) {
            bb = S::Budget::for_steps(70);
            b.run(S::Phase::Search, eval, mb, bb);
        }
        check(same(*a.best().state, *b.best().state) && a.best().energy == b.best().energy,
              "search split exact");
        std::vector<McmcState> va, vb;
        auto ea = [&](const McmcState& x, double, int) { va.push_back(x); };
        auto eb = [&](const McmcState& x, double, int) { vb.push_back(x); };
        ba = S::Budget::for_steps(700);
        a.run(S::Phase::Sample, eval, ma, ba, ea);
        for (int i = 0; i < 100; ++i) {
            bb = S::Budget::for_steps(7);
            b.run(S::Phase::Sample, eval, mb, bb, eb);
        }
        check(va.size() == vb.size(), "split stride size");
        for (std::size_t i = 0; i<va.size(); ++i) check(same(va[i], vb[i]), "split sample exact");

        // 負の対数比-infは評価不要の棄却を表す。
        auto invalid = [](const McmcState&, McmcState&, S::Rng&, const S::MoveContext&) { return -INFINITY; };
        ba = S::Budget::for_steps(17);
        auto r = a.run(S::Phase::Sample, eval, invalid, ba);
        check(r.steps == 17 && r.evaluations == 0 && r.accepted == 0, "invalid proposal");
    }

    struct Observation {
        double input, observed, sigma = 1;
    };

    void observations_and_sync() {
        int predictions = 0, priors = 0;
        auto predict = [&](double input, const McmcState& x) {
            ++predictions;
            return input * x.real[0];
        };
        auto loss = [](const McmcState&, const Observation& o, double y) {
            return S::gaussian_loss(o.observed, y, o.sigma);
        };
        double prior_weight = 0.2;
        auto prior = [&](const McmcState& x) {
            ++priors;
            return prior_weight * x.real[0] * x.real[0];
        };
        auto model = S::make_observation_model(std::vector<Observation>{{1, 2}, {2, 4}}, predict, loss, prior);
        S solver;
        std::vector<McmcState> initial{{{0}, {}}, {{1}, {}}, {{2}, {}}};
        auto budget = S::Budget::for_steps(10);
        auto r = solver.reset(initial, model, budget);
        check(r.evaluations == 3 && predictions == 6 && priors == 3 && r.synchronized, "model init calls");
        check(model.size() == 2 && model.observations()[1].observed == 4, "model read API");
        predictions = priors = 0;
        r = solver.observe(model, std::vector<Observation>{{3, 6}}, budget);
        check(r.evaluations == 3 && predictions == 3 && priors == 0, "one prediction per chain on append");
        check(std::abs(solver.best().energy - model(*solver.best().state)) < 1e-12, "additive matches full");
        budget = S::Budget::for_us(0);
        r = solver.observe(model, std::vector<Observation>{{4, 8}}, budget);
        check(model.size() == 4 && !r.synchronized && !solver.best().state, "zero update registered");

        // 未評価のまま再追加しても、評価済みの先頭3行と事前項を数え直さない。
        predictions = priors = 0;
        r = solver.observe(model, std::vector<Observation>{{5, 10}}, budget);
        budget = S::Budget::for_steps(1);
        r = solver.observe(model, {}, budget);
        check(r.synchronized && r.terms == 6 && predictions == 6 && priors == 0, "extend pending batch");
        auto move = S::make_numeric_move(S::Domain{{{-10, 10, 1}}, {}});
        budget = S::Budget::for_steps(1);
        r = solver.run(S::Phase::Search, model, move, budget);
        check(r.synchronized && model.size() == 5, "resume update once");
        check(std::abs(solver.best().energy - model(*solver.best().state)) < 1e-12, "overlapping updates exact");
        budget = S::Budget::for_steps(20);
        r = solver.replace_observations(model, std::vector<Observation>{{1, -2, 0.5}}, budget);
        check(model.size() == 1 && std::abs(solver.best().energy - model(*solver.best().state)) < 1e-12, "replace full");
        prior_weight = 3;
        solver.refresh(model, budget);
        check(solver.best().energy == model(*solver.best().state), "external prior refresh");

        // 現行評価済みの1候補は全鎖の同期前でも取り出せる。
        using G = McmcEstimator<int>;
        G g;
        std::vector<int> ini{1, 2, 3};
        auto e = [](const int& x) { return static_cast<double>(x * x); };
        auto bg = G::Budget::for_steps(1);
        g.reset(ini, e, bg);
        int calls = 0;
        auto revised = [&](const int& x) {
            if (++calls == 1) bg.deadline = G::Clock::now();
            return e(x) + 10;
        };
        auto rr = g.refresh(revised, bg);
        check(!rr.synchronized && rr.has_estimate && g.best().energy == 11, "first current best");
        auto stay = [](const int&, int&, G::Rng&, const G::MoveContext&) { return 0.0; };
        bg = G::Budget::for_steps(1);
        rr = g.run(G::Phase::Sample, revised, stay, bg);
        check(rr.synchronized && rr.emitted == 1, "sync before sample");
        auto impossible = [](const int&) { return INFINITY; };
        bg = G::Budget::for_steps(1);
        rr = g.refresh(impossible, bg);
        check(rr.stop == G::Stop::NoFiniteState && !g.best().state, "all invalid");
        bg = G::Budget::for_steps(1);
        rr = g.refresh(e, bg);
        check(rr.has_estimate && g.best().energy == 1, "full refresh revives");
        auto delta = [](const int& x) { return -0.5 * x; };
        g.append_energy(delta, bg);
        check(std::abs(g.best().energy - 0.5) < 1e-12, "negative exact delta");
        bg = G::Budget::for_steps(1);
        calls = 0;
        auto next_delta = [&](const int& x) {
            if (++calls == 1) bg.deadline = G::Clock::now();
            return 2.0 * x;
        };
        rr = g.append_energy(next_delta, bg);
        check(!rr.synchronized && g.best().energy == 2.5, "raw delta timeout current best");
        auto combined = [&](const int& x) { return e(x) + 1.5 * x; };
        bg = G::Budget::for_steps(20);
        g.run(G::Phase::Sample, combined, stay, bg, [&](const int& x, double en, int) {
            check(en == combined(x), "raw delta resume full");
        });
    }

    void pending_appends() {
        using G = McmcEstimator<int>;
        using Row = G::Observation<int>;
        G engine({.observation_check_interval = 1});
        auto b = G::Budget::for_steps(1);
        int calls = 0;
        auto predict = [&](int x, int s) {
            if (++calls == 1) b.deadline = G::Clock::now();
            return double(x + s);
        };
        auto prior = [](int s) { return s<0 ? INFINITY : 2.; };
        auto model = G::make_observation_model(std::vector<Row>{{1, 0}, {2, 0}}, predict, G::Gaussian{}, prior);

        // 禁止候補は事前項で打ち切る。次の候補は最初の観測まで計算して中断する。
        std::vector<int> init{-1, 0};
        auto r = engine.reset(init, model, b);
        check(!r.synchronized && r.terms == 3 && !r.has_estimate && calls == 1,
              "partial evaluation after forbidden prior");
        b = G::Budget::for_steps(1);
        r = engine.observe(model, {{3, 0}}, b);
        check(r.synchronized && r.terms == 2 && calls == 3 && engine.best().energy == 9,
              "append continues partial sum");

        // 同期が済んだ後は、観測追加を重ねても追加行しか評価しない。置換なら必ず全評価。
        auto reject = G::symmetric_move([](int, int&, G::Rng&, const G::MoveContext&) { return false; });
        auto session = G::make_session({0}, model, reject, {.sample_stride = 2, .warmup_steps = 2});
        auto step = [&](int steps) {
            return session.sample(G::Budget::for_steps(steps), [](int x) {
                return double(x);
            });
        };
        check(step(2).report.emitted == 0 && step(2).report.emitted == 1, "warmup ends on budget boundary");
        session.add_observations({{4, 0}});
        session.solve_view(G::Budget::for_steps(0));
        session.add_observations({{5, 0}});
        auto samples = step(6);
        check(samples.report.terms == 2 && samples.report.steps == 6 && samples.report.emitted == 2 &&
              samples.summary.count() == 2 && session.best().energy == 29.5, "batched additions and warmup report");
        session.add_observations({{6, 0}});
        session.replace_observations({{2, 0}});
        session.add_observations({{1, 0}});
        r = session.solve_view(G::Budget::for_steps(1));
        check(r.terms == 3 && session.best().energy == 4.5, "replace cancels pending append");
    }

    void interrupted_evaluation() {
        std::vector<Observation> rows;
        for (int i = 1; i <= 31; ++i) rows.push_back({i / 31.0, 2 * i / 31.0});
        S::Budget* running = nullptr;
        int calls = 0;
        bool sliced = false;
        auto predict = [&](double t, const McmcState& x) {
            if (sliced && ++calls % 7 == 0) running->deadline = S::Clock::now();
            return t * x.real[0];
        };
        auto loss = [](const McmcState&, const Observation& o, double y) { return (y - o.observed) * (y - o.observed); };
        auto model = S::make_observation_model(rows, predict, loss);
        auto full = S::make_observation_model(rows, [](double t, const McmcState& x) { return t * x.real[0]; }, loss);
        S a({.seed = 54, .observation_check_interval = 1}), b({.seed = 54, .observation_check_interval = 1});
        auto ma = S::make_numeric_move(S::Domain{{{-5, 5, 1}}, {}}), mb = ma;
        std::vector<McmcState> initial{{{1}, {}}};
        auto ba = S::Budget::for_steps(200), bb = S::Budget::for_steps(200);
        running = &bb;
        a.reset(initial, full, ba);
        b.reset(initial, model, bb);
        std::vector<double> va, vb;
        a.run(S::Phase::Sample, full, ma, ba, [&](const McmcState& x, double, int) { va.push_back(x.real[0]); });
        sliced = true;
        std::uint64_t done = 0;
        while (done<200 || vb.size()<va.size()) {
            bb = S::Budget::for_steps(200 - done);
            auto r = b.run(S::Phase::Sample, model, mb, bb, [&](const McmcState& x, double, int) {
                vb.push_back(x.real[0]);
            });
            done += r.steps;
        }
        check(va == vb && a.best().energy == b.best().energy, "term pause resumes identical trial");

        // 中断途中でモデルを変えた場合は旧部分和と旧試行を破棄する。
        bb = S::Budget::for_steps(100);
        b.run(S::Phase::Warmup, model, mb, bb);
        sliced = false;
        bb = S::Budget::for_steps(100);
        b.observe(model, std::vector<Observation>{{1, -8}}, bb);
        b.run(S::Phase::Sample, model, mb, bb, [&](const McmcState& x, double e, int) {
            check(std::abs(e - model(x)) < 1e-10, "cancel old partial");
        });
        check(std::abs(b.best().energy - model(*b.best().state)) < 1e-10, "updated partial best");
    }

    void deferred_output_and_constraints() {
        using G = McmcEstimator<int>;
        G g;
        bool stop = false;
        auto b = G::Budget::for_steps(1);
        auto e = [&](const int& x) {
            if (stop) b.deadline = G::Clock::now();
            return static_cast<double>(x * x);
        };
        std::vector<int> ini{1};
        g.reset(ini, e, b);
        auto move = [](const int&, int& y, G::Rng&, const G::MoveContext&) {
            y = 0;
            return 0.0;
        };
        stop = true;
        int emitted = 0;
        auto out = [&](const int&, double, int) { ++emitted; };
        auto r = g.run(G::Phase::Sample, e, move, b, out);
        check(r.steps == 1 && emitted == 0, "deferred emission");
        b = G::Budget::for_steps(0);
        r = g.run(G::Phase::Sample, e, move, b, out);
        check(r.steps == 0 && emitted == 1, "flush completed sample");
        using P = McmcEstimator<std::array<int, 5>>;
        P p;
        std::vector<std::array<int, 5>> initial{{4, 3, 2, 1, 0}};
        auto residual = [](const std::array<int, 5>& x) {
            double v = 0;
            for (int i = 0; i < 5; ++i) v += std::abs(x[static_cast<std::size_t>(i)] - i);
            return v;
        };
        auto swap = [](const std::array<int, 5>&, std::array<int, 5>& y, P::Rng& rng, const P::MoveContext&) {
            std::swap(y[static_cast<std::size_t>(rng.integer(5))], y[static_cast<std::size_t>(rng.integer(5))]);
            return 0.0;
        };
        auto bp = P::Budget::for_steps(5000);
        p.reset(initial, residual, bp);
        p.run(P::Phase::Search, residual, swap, bp);
        check(p.best().energy == 0, "permutation initialization");
        auto hard = [&](const std::array<int, 5>& x) { return residual(x) == 0 ? 0.0 : INFINITY; };
        bp = P::Budget::for_steps(30);
        p.refresh(hard, bp);
        p.run(P::Phase::Warmup, hard, swap, bp);
        bp = P::Budget::for_steps(30);
        const auto rp = p.run(P::Phase::Sample, hard, swap, bp, [&](const std::array<int, 5>& x, double en, int) {
            check(residual(x) == 0 && en == 0, "hard support sample");
        });
        check(rp.steps == 30, "hard support transitions");
    }

    void candidate_difference() {
        using G = McmcEstimator<int>;
        struct Energy {
            int offset = 0, candidates = 0;
            double operator()(const int& x) const { return static_cast<double>((x - offset) * (x - offset)); }

            double candidate(const int& old, const int& next, double current) {
                assert(current == (*this)(old));
                ++candidates;
                return current + (next - old) * static_cast<double>(next + old - 2 * offset);
            }
        } energy;
        G a({.seed = 93}), b({.seed = 93});
        std::vector<int> initial{3, -5};
        auto raw = [&](const int& x) { return energy(x); };
        auto move = [](const int&, int& next, G::Rng& r, const G::MoveContext&) {
            next += r.integer(7) - 3;
            return 0.0;
        };
        auto ba = G::Budget::for_steps(1000), bb = ba;
        a.reset(initial, energy, ba);
        b.reset(initial, raw, bb);
        std::vector<int> va, vb;
        auto ea = [&](const int& x, double, int) { va.push_back(x); };
        auto eb = [&](const int& x, double, int) { vb.push_back(x); };
        a.run(G::Phase::Sample, energy, move, ba, ea);
        b.run(G::Phase::Sample, raw, move, bb, eb);
        check(va == vb && energy.candidates == 1000, "pure delta identical transitions");
        energy.offset = 8;
        ba = G::Budget::for_steps(1000);
        a.refresh(energy, ba);
        a.run(G::Phase::Search, energy, move, ba);
        check(a.best().energy == 0, "pure delta after refresh");
    }

    void boundaries_and_random_updates() {
        check(!S::Budget::until(S::Clock::now()).available(), "absolute expired deadline");
        check(!S::Budget::for_steps(0).available(), "zero step budget");
        // 重みを含む観測の追加・変更・削除を繰り返し、全行を再計算した値と照合する。
        using Row = S::Observation<double>;
        std::vector<Row> data;
        auto pred = [](double x, const McmcState& s) { return x * s.real[0] + s.real[1]; };
        auto loss = [](const McmcState&, const Row& row, double y) {
            return S::gaussian_loss(row.value, y, row.scale);
        };
        auto prior = [](const McmcState& s) { return 0.1 * (s.real[0] * s.real[0] + s.real[1] * s.real[1]); };
        auto model = S::make_observation_model(data, pred, loss, prior);
        auto naive = [&](const McmcState& s) {
            double energy = prior(s);
            for (const auto& row : data) {
                const double error = pred(row.input, s) - row.value;
                const double squared = error * error / (row.scale * row.scale);
                energy += row.weight * (squared / 2 + std::log(row.scale));
            }
            return energy;
        };
        S solver;
        auto proposal = S::make_numeric_move(S::Domain{{{-4, 4, 0.4}, {-4, 4, 0.4}}, {}});
        std::vector<McmcState> initial{{{1, 2}, {}}, {{-1, -2}, {}}};
        auto budget = S::Budget::for_steps(1);
        auto report = solver.reset(initial, model, budget);
        check(report.terms == 2 && solver.best().energy == 0.5, "zero observations prior only");
        S::Rng rng(194);
        for (int operation = 0; operation < 500; ++operation) {
            budget = operation % 11 == 0 ? S::Budget::for_us(0) : S::Budget::for_steps(3);
            if (operation % 9 == 0 && !data.empty()) {
                data.erase(data.begin() + rng.integer(static_cast<int>(data.size())));
                solver.replace_observations(model, data, budget);
            } else if (operation % 7 == 0 && !data.empty()) {
                auto& row = data[static_cast<std::size_t>(rng.integer(static_cast<int>(data.size())))];
                row.value = rng.normal();
                row.weight = 0.25 * rng.integer(13);
                solver.replace_observations(model, data, budget);
            } else {
                Row row{rng.normal(), rng.normal(), 0.5 + rng.uniform(), 0.25 * rng.integer(13)};
                data.push_back(row);
                solver.observe(model, {row}, budget);
            }
            if (auto best = solver.best(); best.state) {
                check(std::abs(best.energy - naive(*best.state)) < 1e-8, "random update current best");
            }
            budget = S::Budget::for_steps(5);
            solver.run(S::Phase::Sample, model, proposal, budget, [&](const McmcState& s, double e, int) {
                check(std::abs(e - naive(s)) < 1e-8, "random operation sample energy");
            });
            check(model.size() == data.size(), "random update data count");
        }

        // デフォルトコンストラクタのないユーザー型も利用できる。
        struct NoDefault {
            int value;
            explicit NoDefault(int x) : value(x) {}
        };
        using G = McmcEstimator<NoDefault>;
        G g;
        std::vector<NoDefault> start{NoDefault(3)};
        auto eval = [](const NoDefault& x) { return static_cast<double>(x.value * x.value); };
        auto move = [](const NoDefault&, NoDefault& y, G::Rng&, const G::MoveContext&) {
            y.value = 0;
            return 0.0;
        };
        auto b = G::Budget::for_steps(1);
        g.reset(start, eval, b);
        g.run(G::Phase::Search, eval, move, b);
        check(g.best().energy == 0, "non default state");

        // 推定値に応じた観測選択と、既知の経路情報の訂正。
        bool shortcut = true;
        double known_multiplier = 1;
        struct Query {
            int input;
            double observed;
        };
        auto graph_predict = [&](int input, const McmcState& s) {
            if (input) return s.real[static_cast<std::size_t>(input - 1)];
            const double via = s.real[0] + s.real[1];
            return shortcut ? std::min(via, known_multiplier * s.real[2]) : via;
        };
        auto graph_loss = [](const McmcState&, const Query& q, double y) { return (q.observed - y) * (q.observed - y); };
        auto graph_model = S::make_observation_model(std::vector<Query>{{0, 2}}, graph_predict, graph_loss);
        auto graph_move = S::make_numeric_move(S::Domain{{{0.1, 5, 0.5}, {0.1, 5, 0.5}, {0.1, 5, 0.5}}, {}});
        const McmcState hidden{{1, 2, 2}, {}};
        S graph_solver;
        std::vector<McmcState> graph_start{{{3, 3, 4}, {}}};
        auto gb = S::Budget::for_steps(100);
        graph_solver.reset(graph_start, graph_model, gb);
        for (int turn = 0; turn<16; ++turn) {
            const auto& x = *graph_solver.best().state;
            const int query = 1 + static_cast<int>(std::max_element(x.real.begin(), x.real.end()) - x.real.begin());
            gb = S::Budget::for_steps(100);
            graph_solver.observe(graph_model, std::vector<Query>{{query, graph_predict(query, hidden)}}, gb);
            if (turn == 8) {
                shortcut = false;
                known_multiplier = 2;
                graph_solver.refresh(graph_model, gb);
            }
            graph_solver.run(S::Phase::Search, graph_model, graph_move, gb);
            check(std::abs(graph_solver.best().energy - graph_model(*graph_solver.best().state)) < 1e-9, "adaptive input and graph refresh");
        }
    }

    void shared_evaluation() {
        using G = McmcEstimator<int>;
        G g;
        auto budget = G::Budget::for_steps(1);
        std::vector<int> initial{3, 1, 2};
        auto energy = [](int x) { return double(x); };
        g.reset(initial, energy, budget);

        // 最良候補は中央の鎖。最初の1件で中断し、再開時もその候補は評価し直さない。
        std::vector<int> visited;
        auto record = [&](int x) {
            visited.push_back(x);
            if (visited.size() == 1) budget.deadline = G::Clock::now();
            return -double(x);
        };
        auto report = g.refresh(record, budget);
        check(!report.synchronized && g.best().energy == -1, "priority before chains");
        budget = G::Budget::for_steps(1);
        auto stay = [](int, int&, G::Rng&, const G::MoveContext&) { return -INFINITY; };
        report = g.run(G::Phase::Sample, record, stay, budget);
        check(report.synchronized && visited == std::vector<int>{1, 3, 2} && g.best().energy == -3,
              "resume skips the chain evaluated first");

        // 旧状態と同点でも、鎖が移動したら更新後の評価は別々に必要。
        initial = {1};
        budget = G::Budget::for_steps(1);
        auto flat = [](int) { return 0.; };
        g.reset(initial, flat, budget);
        auto advance = [](int, int& next, G::Rng&, const G::MoveContext&) {
            next = 2;
            return 0.;
        };
        g.run(G::Phase::Search, flat, advance, budget);
        budget = G::Budget::for_steps(1);
        report = g.refresh(energy, budget);
        check(report.evaluations == 2 && *g.best().state == 1, "previous best outside chain");
        g.run(G::Phase::Sample, energy, stay, budget, [&](int x, double e, int) {
            check(x == 2 && e == 2, "equal energy did not alias distinct states");
        });
    }

    void callback_inputs() {
        // 状態を変更できる引数は提案先だけ。期限が既に過ぎていれば最初から終端温度にする。
        using G = McmcEstimator<int>;
        auto move = [&](auto& old, int& next, G::Rng&, const G::MoveContext& ctx) {
            static_assert(std::is_const_v<std::remove_reference_t<decltype(old)>>);
            check(ctx.temperature == (ctx.phase == G::Phase::Search ? 0.25 : 1), "expired cooling deadline");
            next = old - 1;
            return 0.;
        };
        auto energy = [](int x) { return double(x); };
        auto session = G::make_session({3}, energy, G::hastings_move(move),
            {.end_temperature = 0.25, .cooling_deadline = G::Clock::time_point::min(), .warmup_steps = 0});
        auto budget = G::Budget::for_steps(1);
        session.solve_view(budget);
        session.sample_each(budget, [&](auto& state, auto& value, int) {
            static_assert(std::is_const_v<std::remove_reference_t<decltype(state)>>);
            static_assert(std::is_const_v<std::remove_reference_t<decltype(value)>>);
            check(state == 1 && value == 1, "read-only sample");
        });
    }

    void noop_updates_and_cooling(bool skip_cooling = false) {
        using G = McmcEstimator<int>;
        auto energy = [](const int& x) { return static_cast<double>(x * x); };
        if (!skip_cooling) for (bool expired_time : {false, true}) {
            G g;
            std::vector<int> initial{1};
            auto budget = G::Budget::for_steps(1);
            g.reset(initial, energy, budget);
            std::vector<double> temperatures;
            auto stay = [&](const int&, int&, G::Rng&, const G::MoveContext& ctx) {
                temperatures.push_back(ctx.temperature);
                return 0.0;
            };
            budget = expired_time ? G::Budget::for_us(0) : G::Budget::for_steps(0);
            g.run(G::Phase::Search, energy, stay, budget);
            check(temperatures.empty(), "zero budget starts no trial");
            budget = G::Budget::for_steps(4);
            g.run(G::Phase::Search, energy, stay, budget);
            for (int i = 0; i < 4; ++i)
                check(std::abs(temperatures[static_cast<std::size_t>(i)] - std::exp(i / 4.0 * std::log(0.001))) < 1e-14, "zero budget preserves automatic cooling");
        }
        auto predict = [](double x, const McmcState& s) { return x * s.real[0]; };
        auto loss = [](const McmcState&, const Observation& o, double y) { return (y - o.observed) * (y - o.observed); };
        auto model = S::make_observation_model(std::vector<Observation>{{1, 2}}, predict, loss);
        S g({.sample_stride = 3});
        std::vector<McmcState> initial{{{1}, {}}};
        auto b = S::Budget::for_steps(2);
        g.reset(initial, model, b);
        auto stay = [](const McmcState&, McmcState&, S::Rng&, const S::MoveContext&) { return 0.0; };
        g.run(S::Phase::Sample, model, stay, b);
        const auto before = g.best();
        b = S::Budget::for_us(0);
        auto r = g.observe(model, std::vector<Observation>{}, b);
        check(r.synchronized && r.evaluations == 0 && g.best().state == before.state,
              "empty observe keeps current result");
        b = S::Budget::for_steps(1);
        r = g.run(S::Phase::Sample, model, stay, b);
        check(r.emitted == 1, "empty observe keeps sample stride");

        // 更新待ちの空追加は、登録し直さず同期だけを継続する。
        b = S::Budget::for_us(0);
        g.observe(model, std::vector<Observation>{{2, 5}}, b);
        b = S::Budget::for_steps(1);
        r = g.observe(model, std::vector<Observation>{}, b);
        check(r.synchronized && model.size() == 2 && g.best().energy == model(*g.best().state),
              "empty observe resumes pending update");

        // 評価途中と未出力標本がある場合も空追加で捨てない。
        bool slice = false;
        int terms = 0, proposals = 0;
        auto slow_predict = [&](double x, const McmcState& s) {
            if (slice && ++terms == 1) b.deadline = S::Clock::now();
            return predict(x, s);
        };
        auto slow = S::make_observation_model(std::vector<Observation>{{1, 2}, {2, 5}}, slow_predict, loss);
        S h({.observation_check_interval = 1});
        b = S::Budget::for_steps(1);
        h.reset(initial, slow, b);
        auto move = [&](const McmcState&, McmcState& x, S::Rng&, const S::MoveContext&) {
            ++proposals;
            x.real[0] = 2;
            return 0.0;
        };
        slice = true;
        auto first = h.run(S::Phase::Sample, slow, move, b);
        check(first.steps == 0 && proposals == 1, "partial candidate prepared");
        h.observe(slow, std::vector<Observation>{}, b);
        slice = false;
        b = S::Budget::for_steps(1);
        r = h.run(S::Phase::Sample, slow, move, b);
        check(r.steps == 1 && r.terms == 1 && proposals == 1, "empty observe keeps partial trial");
        auto expiring = [&](const McmcState& x) {
            b.deadline = S::Clock::now();
            return slow(x);
        };
        b = S::Budget::for_steps(1);
        r = h.run(S::Phase::Sample, expiring, move, b);
        check(r.steps == 1 && r.emitted == 0, "sample waiting for output");
        h.observe(slow, std::vector<Observation>{}, b);
        b = S::Budget::for_steps(0);
        r = h.run(S::Phase::Sample, slow, move, b);
        check(r.steps == 0 && r.emitted == 1, "empty observe keeps deferred output");
    }

    void delta_model_timeout() {
        using G = McmcEstimator<int>;
        struct Row {
            int input;
        };
        G g({.observation_check_interval = 1});
        auto b = G::Budget::for_steps(1);
        auto predict = [](int input, const int& x) { return static_cast<double>(input * x * x); };
        auto loss = [](const int&, const Row&, double y) { return y; };
        auto prior = [](const int& x) { return 5.0 * x * x; };
        auto full = G::make_observation_model(std::vector<Row>{{1}, {2}, {3}}, predict, loss, prior);
        std::vector<int> initial{3};
        g.reset(initial, full, b);
        auto reject = [](const int&, int& next, G::Rng&, const G::MoveContext&) {
            next = 1;
            return -1000.0;
        };
        g.run(G::Phase::Sample, full, reject, b);
        check(*g.best().state == 1, "priority candidate outside chain");
        int calls = 0;
        auto stop = [&](int input, const int& x) {
            if (++calls == 1) b.deadline = G::Clock::now();
            return predict(input, x);
        };
        auto delta = G::make_observation_model(std::vector<Row>{{10}, {20}, {30}}, stop, loss);
        b = G::Budget::for_steps(1);
        g.append_energy(delta, b);
        auto updated = G::make_observation_model(std::vector<Row>{{1}, {2}, {3}, {10}, {20}, {30}}, predict, loss, prior);
        auto stay = [](const int&, int&, G::Rng&, const G::MoveContext&) { return 0.0; };
        b = G::Budget::for_steps(2);
        g.run(G::Phase::Sample, updated, stay, b, [&](const int& x, double e, int) {
            check(e == updated(x), "delta model resumed chain");
        });
        check(g.best().energy == updated(*g.best().state) && g.best().energy == 71,
              "delta model timeout keeps full energy");
    }

    void fixed_dimensions() {
        S::Domain small{{{-INFINITY, INFINITY, 1}}, {}}, padded = small;
        padded.real.resize(33, {5, 5, 1});
        auto a = S::make_numeric_move(small, {.adapt = false, .difference_probability = 1, .stretch_probability = 0});
        auto b = S::make_numeric_move(padded, {.adapt = false, .difference_probability = 1, .stretch_probability = 0});
        std::vector<McmcState> pa, pb;
        for (int i = 0; i < 4; ++i) {
            pa.push_back({{i - 1.5}, {}});
            pb.push_back({std::vector<double>(33, 5), {}});
            pb.back().real[0] = pa.back().real[0];
        }
        S::Rng ra(514), rb(514);
        for (int i = 0; i < 200; ++i) {
            const auto j = static_cast<std::size_t>(i % 4);
            auto x = pa[j], y = pb[j];
            const double qa = a(pa[j], x, ra, {S::Phase::Sample, 1, j, pa, 1});
            const double qb = b(pb[j], y, rb, {S::Phase::Sample, 1, j, pb, 1});
            check(qa == qb && x.real[0] == y.real[0], "fixed dimensions do not shrink difference proposal");
            check(std::all_of(y.real.begin() + 1, y.real.end(), [](double v) {
                return v == 5;
            }), "difference preserves fixed coordinates");
        }

        // 実数が全固定なら、カテゴリの座標提案へ進む。
        S::Domain fixed{{{5, 5, 1}}, {{0, 2, true}}};
        auto categorical = S::make_numeric_move(fixed, {.difference_probability = 1, .stretch_probability = 0});
        std::vector<McmcState> population(4, McmcState{{5}, {0}});
        S::Rng r(997);
        int changed = 0;
        for (int i = 0; i < 300; ++i) {
            auto candidate = population[0];
            categorical(population[0], candidate, r, {S::Phase::Sample, 1, 0, population, 1});
            changed += candidate.discrete[0] != 0;
        }
        check(changed>150, "fixed real coordinates cannot block categorical moves");
    }

    void structured_observations() {
        using G = McmcEstimator<int>;
        struct Row {
            std::array<int, 2> input;
            std::array<std::optional<int>, 2> observed;
        };
        auto pred = [](const std::array<int, 2>& x, const int& s) {
            return std::array<int, 2>{(x[0] + s) % 3, (x[1] + 2 * s) % 3};
        };
        auto loss = [](const int&, const Row& o, const std::array<int, 2>& p) {
            double e = 0;
            for (std::size_t i = 0; i < 2; ++i) if (o.observed[i]) e -= std::log(*o.observed[i] == p[i] ? 0.8 : 0.1);
            return e;
        };
        auto prior = [](const int& s) { return -std::log((s + 1) / 6.0); };
        std::vector<Row> rows{{{0, 1}, {1, std::nullopt}}, {{2, 0}, {0, 2}}};
        auto model = G::make_observation_model(rows, pred, loss, prior);
        auto naive = [&](const int& s) {
            double e = prior(s);
            for (const auto& row : rows) e += loss(s, row, pred(row.input, s));
            return e;
        };
        G g;
        auto b = G::Budget::for_steps(10);
        std::vector<int> initial{0, 1, 2};
        g.reset(initial, model, b);
        Row row{{1, 1}, {std::nullopt, 0}};
        rows.push_back(row);
        g.observe(model, std::vector<Row>{row}, b);
        for (int i = 0; i < 3; ++i) check(model(i) == naive(i), "structured partial categorical observation");
        auto move = [](const int&, int& next, G::Rng& r, const G::MoveContext&) {
            next = r.integer(3);
            return 0.0;
        };
        g.run(G::Phase::Sample, model, move, b, [&](const int& s, double e, int) {
            check(e == naive(s), "structured observation sample energy");
        });
    }

    void reverse_proposals() {
        S::Domain domain{{{-INFINITY, INFINITY, 0.5}}, {}};
        auto move = S::make_numeric_move(domain);
        std::vector<McmcState> states{{{0}, {}}};
        S::Rng rng(950);
        S::MoveContext ctx{S::Phase::Search, 1, 0, states, 1};
        auto next = states[0];
        move(states[0], next, rng, ctx);
        const double first = next.real[0];
        check(first != 0, "nonzero initial proposal");
        move.feedback(false, ctx);
        next = states[0];
        move(states[0], next, rng, ctx);
        check(next.real[0] == -first, "rejected search proposal tries opposite direction");
        move.feedback(false, ctx);
        next = states[0];
        move(states[0], next, rng, ctx);
        check(next.real[0] != first && next.real[0] != -first, "only one reverse attempt");
        move.feedback(false, ctx);
        ctx.phase = S::Phase::Sample;
        auto reference = move;
        S::Rng reference_rng = rng;
        next = states[0];
        move(states[0], next, rng, ctx);
        auto expected = states[0];
        reference(states[0], expected, reference_rng, ctx);
        for (int i = 0; i < 100; ++i) {
            move.feedback(i % 2 == 0, ctx);
            next = states[0];
            expected = states[0];
            move(states[0], next, rng, ctx);
            reference(states[0], expected, reference_rng, ctx);
            check(next.real == expected.real, "sampling does not use acceptance history");
        }
        ctx.phase = S::Phase::Search;
        move.feedback(false, ctx);
        const double queued = -next.real[0];
        ++ctx.revision;
        next = states[0];
        move(states[0], next, rng, ctx);
        check(next.real[0] != queued, "revision discards queued search direction");
        domain = { {}, {{-5, 5, false}} };
        move = S::make_numeric_move(domain, {.adapt = false});
        states = {{{}, {0}}};
        ctx = {S::Phase::Search, 1, 0, states, 2};
        bool checked = false;
        for (int i = 0; i < 100 && !checked; ++i) {
            next = states[0];
            move(states[0], next, rng, ctx);
            if (next.discrete[0] != 0 && std::abs(next.discrete[0]) <= 5) {
                const auto delta = next.discrete[0];
                move.feedback(false, ctx);
                next = states[0];
                move(states[0], next, rng, ctx);
                check(next.discrete[0] == -delta, "integer reverse uses rounded step");
                checked = true;
            }
            else move.feedback(true, ctx);
        }
        check(checked, "integer reverse exercised");

        // 実行を分割しても、反対方向を試す予約と尺度調整用の集計を保つ。
        domain = {{{-8, 8, 1}, {-8, 8, 1}}, {}};
        states = {{{3, 3}, {}}};
        auto eval = [](const McmcState& x) {
            return std::pow(x.real[0] - 0.7, 2) + 4 * std::pow(x.real[1] + 1, 2) + 0.2 * std::sin(x.real[0] * x.real[1]);
        };
        S a({.seed = 843, .cooling_steps = 5000}), b({.seed = 843, .cooling_steps = 5000});
        auto ma = S::make_numeric_move(domain), mb = S::make_numeric_move(domain);
        auto ba = S::Budget::for_steps(5000), bb = S::Budget::for_steps(1);
        a.reset(states, eval, ba);
        b.reset(states, eval, bb);
        a.run(S::Phase::Search, eval, ma, ba);
        for (int i = 0; i < 1000; ++i) {
            bb = S::Budget::for_steps(5);
            b.run(S::Phase::Search, eval, mb, bb);
        }
        check(a.best().energy == b.best().energy && same(*a.best().state, *b.best().state),
              "single-chain search slicing");
        std::vector<double> xa, xb;
        ba = S::Budget::for_steps(300);
        bb = S::Budget::for_steps(300);
        a.run(S::Phase::Sample, eval, ma, ba, [&](const McmcState& x, double, int) {
            xa.insert(xa.end(), x.real.begin(), x.real.end());
        });
        b.run(S::Phase::Sample, eval, mb, bb, [&](const McmcState& x, double, int) {
            xb.insert(xb.end(), x.real.begin(), x.real.end());
        });
        check(xa == xb, "sliced search retains RNG and scales before Sample");
    }

    void coordinate_sweeps() {
        // 固定座標を飛ばし、各鎖が独立に一巡する。片方の鎖だけ反対方向を試す。
        S::Domain domain{{{-INFINITY, INFINITY, 1}, {7, 7, 1},
                          {-INFINITY, INFINITY, 1}, {-INFINITY, INFINITY, 1}}, {}};
        std::vector<McmcState> states(2, McmcState{{0, 7, 0, 0}, {}});
        S::Rng random(509);
        auto move = S::make_numeric_move(domain, {.adapt = false, .stretch_probability = 0});
        std::array<int, 2> visited{};
        McmcState rejected;
        for (int turn = 0; turn < 4; ++turn) {
            for (std::size_t id = 0; id < states.size(); ++id) {
                if (id == 1 && turn == 3) continue;
                const S::MoveContext ctx{S::Phase::Search, 1, id, states, 1};
                auto next = states[id];
                check(move(states[id], next, random, ctx) == 0, "unbounded coordinate proposal");
                check(next.real[1] == 7, "fixed coordinate skipped");
                if (id == 0 && turn == 1) {
                    for (std::size_t k : {0u, 2u, 3u})
                        check(next.real[k] == -rejected.real[k], "reverse despite intervening chain");
                } else {
                    for (int k : {0, 2, 3})
                        if (next.real[static_cast<std::size_t>(k)] != 0) visited[id] |= 1 << k;
                }
                const bool reject = id == 0 && turn == 0;
                if (reject) rejected = next;
                move.feedback(!reject, ctx);
            }
        }
        check(visited[0] == 13 && visited[1] == 13, "each chain covers every movable coordinate");

        // 複数の鎖に再試行を残したまま観測を改訂し、新しい提案器と照合する。
        for (std::size_t id = 0; id < states.size(); ++id) {
            const S::MoveContext ctx{S::Phase::Search, 1, id, states, 1};
            auto next = states[id];
            move(states[id], next, random, ctx);
            move.feedback(false, ctx);
        }
        auto fresh = S::make_numeric_move(domain, {.adapt = false, .stretch_probability = 0});
        auto reference = random;
        for (std::size_t id = 0; id < states.size(); ++id) {
            const S::MoveContext ctx{S::Phase::Search, 1, id, states, 2};
            auto next = states[id], expected = next;
            move(states[id], next, random, ctx);
            fresh(states[id], expected, reference, ctx);
            check(same(next, expected), "revision restarts all sweeps and clears all retries");
        }
    }

    void stretch_geometry() {
        S::Domain domain{{{-INFINITY, INFINITY, 1}, {-INFINITY, INFINITY, 1}, {7, 7, 1}}, {}};
        auto move = S::make_numeric_move(domain, {.adapt = false, .stretch_probability = 1});
        std::vector<McmcState> states{{{2, 4, 7}, {}}, {{0, 0, 7}, {}}};
        S::Rng rng(257);
        S::MoveContext ctx{S::Phase::Sample, 1, 0, states, 1};
        double sum = 0;
        for (int i = 0; i < 20000; ++i) {
            auto next = states[0];
            const double q = move(states[0], next, rng, ctx);
            const double z = next.real[0] / 2;
            check(z >= 0.5 && z <= 2 && next.real[1] == 2 * next.real[0] && next.real[2] == 7, "stretch geometry and fixed coordinate");
            check(std::abs(q - std::log(z)) < 1e-14, "stretch ratio counts only active dimensions");
            sum += z;
        }
        check(std::abs(sum / 20000 - 7.0 / 6) < 0.01, "stretch factor density");

        // 伸縮提案で範囲外に出たら、端に寄せずに棄却する。
        domain = {{{0, 1, 0.2}, {0, 1, 0.2}}, {}};
        move = S::make_numeric_move(domain, {.adapt = false, .stretch_probability = 1});
        states = {{{0.9, 0.9}, {}}, {{0.1, 0.1}, {}}};
        ctx = {S::Phase::Sample, 1, 0, states, 2};
        int rejected = 0;
        for (int i = 0; i < 300; ++i) {
            auto next = states[0];
            const double q = move(states[0], next, rng, ctx);
            if (q == -INFINITY) ++rejected;
        }
        check(rejected > 30, "stretch rejects points outside the domain");
    }

    void stretch_stationary() {
        S::Domain domain{{{0, INFINITY, 0.5}, {0, INFINITY, 0.5}, {0, INFINITY, 0.5}, {0, INFINITY, 0.5}}, {{0, 1, true}}};
        auto move = S::make_numeric_move(domain, {.stretch_probability = 0.5});
        auto energy = [](const McmcState& x) {
            double e = x.discrete[0] ? -std::log(3.0) : 0;
            for (double z : x.real) {
                if (z <= 0) return INFINITY + 0.0;
                e += z - std::log(z);
            }
            return e;
        };
        std::vector<McmcState> states(6, McmcState{{1, 1, 1, 1}, {0}});
        S solver({.seed = 521});
        auto b = S::Budget::for_steps(50000);
        solver.reset(states, energy, b);
        solver.run(S::Phase::Warmup, energy, move, b);
        std::array<double, 4> sum{}, square{};
        int one = 0;
        b = S::Budget::for_steps(500000);
        solver.run(S::Phase::Sample, energy, move, b, [&](const McmcState& x, double, int) {
            one += x.discrete[0] != 0;
            for (std::size_t j = 0; j < 4; ++j) {
                sum[j] += x.real[j];
                square[j] += x.real[j] * x.real[j];
            }
        });
        for (std::size_t j = 0; j < 4; ++j) {
            check(std::abs(sum[j] / 500000 - 2) < 0.08, "Gamma mean with stretch");
            check(std::abs(square[j] / 500000 - 6) < 0.45, "Gamma second moment with stretch");
        }
        check(std::abs(one / 500000.0 - 0.75) < 0.025, "mixed categorical stationary mass");
    }

    void discrete_kernel() {
        // カテゴリの自己遷移を許しても提案は対称。探索では必ず別のIDに移してよい。
        S::Domain domain{{}, {{-2, 1, true}}};
        auto move = S::make_numeric_move(domain, {.adapt = false});
        S::Rng rng(67143);
        std::vector<McmcState> states{{{}, {-2}}};
        for (int source = -2; source <= 1; ++source) {
            states[0].discrete[0] = source;
            std::array<int, 4> counts{};
            for (int i = 0; i < 40000; ++i) {
                auto next = states[0];
                const double q = move(states[0], next, rng, {S::Phase::Sample, 1, 0, states, 1});
                ++counts[static_cast<std::size_t>(next.discrete[0] + 2)];
                check(q == 0 || (q == -INFINITY && next.discrete == states[0].discrete),
                      "category ratio and unchanged rejection");
            }
            for (int destination = -2; destination <= 1; ++destination) {
                const double expected = destination == source ? 0.025 : 0.325;
                check(std::abs(counts[static_cast<std::size_t>(destination + 2)] / 40000.0 - expected) < 0.012, "lazy categorical proposal mass");
            }
            for (int i = 0; i < 100; ++i) {
                auto next = states[0];
                move(states[0], next, rng, {S::Phase::Search, 1, 0, states, 1});
                check(next.discrete[0] != source, "categorical Search avoids self proposals");
            }
        }

        // 偶数間隔の採取でも二値変数が片方の値に固定されないことを確かめる。
        for (bool categorical : {false, true}) for (std::uint64_t stride : {2, 6, 11}) {
            domain = {{}, {{0, 1, categorical}}};
            move = S::make_numeric_move(domain);
            S solver({.seed = 7361 + stride, .sample_stride = stride});
            states = {{{}, {0}}};
            auto energy = [](const McmcState&) { return 0.0; };
            auto b = S::Budget::for_steps(20000);
            solver.reset(states, energy, b);
            solver.run(S::Phase::Warmup, energy, move, b);
            std::uint64_t count = 0, one = 0;
            b = S::Budget::for_steps(180000);
            auto r = solver.run(S::Phase::Sample, energy, move, b, [&](const McmcState& x, double, int) {
                ++count;
                one += x.discrete[0] != 0;
            });
            check(count == 180000 / stride && r.emitted == count, "binary sample stride");
            check(std::abs(static_cast<double>(one) / static_cast<double>(count) - 0.5) < 0.04, "binary lazy stationary mass after thinning");
        }

        // 整数の非一様な分布を列挙して正規化し、採取結果と比較する。
        domain = {{}, {{-4, 4, false}}};
        move = S::make_numeric_move(domain);
        states = {{{}, {-4}}, {{}, {4}}};
        auto energy = [](const McmcState& x) {
            return 0.5 * std::pow((static_cast<double>(x.discrete[0]) - 0.7) / 0.55, 2);
        };
        S solver({.seed = 731942});
        auto b = S::Budget::for_steps(50000);
        solver.reset(states, energy, b);
        solver.run(S::Phase::Warmup, energy, move, b);
        std::array<double, 9> counts{}, expected{};
        double sum = 0;
        for (int i = -4; i <= 4; ++i) sum += (expected[static_cast<std::size_t>(i + 4)] = std::exp(-energy(McmcState{{}, {i}})));
        b = S::Budget::for_steps(400000);
        solver.run(S::Phase::Sample, energy, move, b, [&](const McmcState& x, double e, int) {
            ++counts[static_cast<std::size_t>(x.discrete[0] + 4)];
            check(e == energy(x), "integer sample energy");
        });
        for (std::size_t i = 0; i < 9; ++i) check(std::abs(counts[i] / 400000 - expected[i] / sum) < 0.015, "integer target probability");
    }

    void self_evaluation_elision() {
        // 同じ値への提案を毎回再評価する場合と、状態の推移が完全に一致することを確かめる。
        struct Reevaluate {
            S::NumericMove move;
            double operator()(const McmcState& old, McmcState& next, S::Rng& rng, const S::MoveContext& ctx) {
                const double q = move(old, next, rng, ctx);
                return q == -INFINITY && same(old, next) ? 0 : q;
            }

            void feedback(bool accepted, const S::MoveContext& ctx) { move.feedback(accepted, ctx); }
        };
        S::Domain domain{{}, {{-4, 4, false}, {0, 2, true}}};
        auto ma = S::make_numeric_move(domain);
        Reevaluate mb{S::make_numeric_move(domain)};
        S a({.seed = 17, .sample_stride = 3, .cooling_steps = 10000}), b({.seed = 17, .sample_stride = 3, .cooling_steps = 10000});
        std::vector<McmcState> initial{{{}, {1, 0}}};
        auto eval = [](const McmcState& x) {
            return 0.5 * std::pow((static_cast<double>(x.discrete[0]) - 0.3) / 0.7, 2) + 0.6 * static_cast<double>(x.discrete[1]);
        };
        auto ba = S::Budget::for_steps(10000), bb = ba;
        a.reset(initial, eval, ba);
        b.reset(initial, eval, bb);
        std::uint64_t avoided = 0;
        for (auto phase : {S::Phase::Search, S::Phase::Warmup, S::Phase::Sample}) {
            std::vector<McmcState> xa, xb;
            ba = S::Budget::for_steps(30000);
            bb = ba;
            auto ra = a.run(phase, eval, ma, ba, [&](const McmcState& x, double, int) { xa.push_back(x); });
            auto rb = b.run(phase, eval, mb, bb, [&](const McmcState& x, double, int) { xb.push_back(x); });
            check(a.best().energy == b.best().energy && same(*a.best().state, *b.best().state),
                  "elision retains best");
            check(ra.steps == rb.steps && ra.emitted == rb.emitted && xa.size() == xb.size(),
                  "elision retains step and sample counts");
            for (std::size_t i = 0; i < xa.size(); ++i) check(same(xa[i], xb[i]), "elision exact sample trajectory");
            check(ra.evaluations < rb.evaluations, "self proposals skip expensive evaluation");
            avoided += rb.evaluations - ra.evaluations;
        }
        check(avoided > 100, "self elision exercised");
    }

    void reflected_real_kernel() {
        // 両端が有限の範囲、片側だけ有限の範囲、固定座標を試す。
        for (int mode = 0; mode < 3; ++mode) {
            S::Domain domain{{{mode == 2 ? -INFINITY : 0, mode == 1 ? INFINITY : 1, 20}, {7, 7, 1}}, {}};
            auto move = S::make_numeric_move(domain, {.adapt = false, .stretch_probability = 0});
            std::vector<McmcState> initial{{{0.4, 7}, {}}};
            S::Rng rng(8231 + mode);
            int rejected = 0;
            for (int i = 0; i < 1000; ++i) {
                auto next = initial[0];
                const double q = move(initial[0], next, rng, {S::Phase::Sample, 1, 0, initial, 1});
                check(q == 0 && next.real[0] >= domain.real[0].lower && next.real[0] <= domain.real[0].upper && next.real[1] == 7,
                      "coordinate reflection stays within bounds");
                next = initial[0];
                rejected += move(initial[0], next, rng, {S::Phase::Search, 1, 0, initial, 1}) == -INFINITY;
            }
            check(rejected > 200, "Search retains original boundary rejection");
        }

        // 有界な区間について、一様分布に加え非一様な密度も検査する。
        S::Domain domain{{{0, 1, 0.4}}, {}};
        auto move = S::make_numeric_move(domain);
        std::vector<McmcState> initial{{{0.1}, {}}, {{0.9}, {}}};
        auto beta = [](const McmcState& x) {
            const double z = x.real[0];
            return z > 0 && z < 1 ? -std::log(z) - 4 * std::log1p(-z) : INFINITY;
        };
        S solver({.seed = 2583});
        auto b = S::Budget::for_steps(20000);
        solver.reset(initial, beta, b);
        solver.run(S::Phase::Warmup, beta, move, b);
        double sum = 0, square = 0;
        b = S::Budget::for_steps(400000);
        solver.run(S::Phase::Sample, beta, move, b, [&](const McmcState& x, double e, int) {
            sum += x.real[0];
            square += x.real[0] * x.real[0];
            check(e == beta(x), "Beta reflected sample energy");
        });
        check(std::abs(sum / 400000 - 2.0 / 7) < 0.006, "Beta mean under reflection");
        check(std::abs(square / 400000 - 3.0 / 28) < 0.006, "Beta second moment under reflection");
    }

    void run() {
        debug_output();
        discrete_kernel();
        self_evaluation_elision();
        reflected_real_kernel();
        rng();
        generic_and_asymmetric();
        standard_losses();
        observation_scales();
        observation_weights();
        prior_and_observations();
        gaussian_and_numeric();
        continuation();
        observations_and_sync();
        pending_appends();
        interrupted_evaluation();
        deferred_output_and_constraints();
        candidate_difference();
        boundaries_and_random_updates();
        shared_evaluation();
        callback_inputs();
        noop_updates_and_cooling();
        delta_model_timeout();
        fixed_dimensions();
        structured_observations();
        reverse_proposals();
        coordinate_sweeps();
        stretch_geometry();
        stretch_stationary();
        std::cout << "PASS " << checks << " checks\n";
    }
};

int main(int argc, char** argv) {
    if (argc > 1) {
        const std::string name = argv[1];
        if (name == "debug_output") {
            McmcEstimatorTests tests;
            tests.debug_output();
            std::cout<<"PASS "<<tests.checks<<" debug output checks\n";
        }
        if (name == "review_noop") McmcEstimatorTests{}.noop_updates_and_cooling();
        if (name == "review_empty") McmcEstimatorTests{}.noop_updates_and_cooling(true);
        if (name == "review_delta") McmcEstimatorTests{}.delta_model_timeout();
        if (name == "review_fixed") McmcEstimatorTests{}.fixed_dimensions();
        if (name == "bad_sigma") McmcEstimator<>::gaussian_loss(0, 0, 0);
        if (name == "bad_rng") McmcEstimator<>::Rng(1).integer(0);
        if (name == "bad_stride") {
            McmcEstimator<> solver({.sample_stride = 0});
            (void)solver;
        }
        if (name == "bad_mixture") {
            auto move = McmcEstimator<>::make_numeric_move({}, {.difference_probability = 0.8, .stretch_probability = 0.3});
            (void)move;
        }
        if (name == "bad_energy") {
            McmcEstimator<int> solver;
            std::vector<int> initial{1};
            auto b = McmcEstimator<int>::Budget::for_steps(1);
            auto eval = [](const int&) {
                return std::numeric_limits<double>::quiet_NaN();
            };
            solver.reset(initial, eval, b);
        }
        return 0;
    }
    McmcEstimatorTests{}.run();
}
#endif
