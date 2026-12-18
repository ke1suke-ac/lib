#pragma once
#include <bits/stdc++.h>

// 能動的クエリ選択。重み付き仮説と観測モデルから、次の質問と最終行動を選ぶ。
// モデルは整数の確定回答、二値の回答1の確率、または正規化済みの確率列を返す。
// 仮説本体・合法手・実際の入出力は呼び出し側が所有する。情報量の単位はビット。
// N: 仮説数、Q: 質問数、K: 回答数、G: ラベル数、A: 提出行動数。計算量は予測1回を定数としたもの。
// 計算は double。値・損失・費用・累積対数尤度は、差・積・二乗・総和も有限になる尺度で渡す。
// 極小の経路確率は0に丸まり、ほぼ同点の順位や桁の大きく違う対数尤度の累積は丸めに左右される。
// 先読みは D=min(turns,Q) 問を使う。仮説を条件に回答は独立、残りの質問は常に合法とする。
// 各選択は現在のモデル・重みを読むだけ。同点は元の候補順で解決する。モデルは const 呼び出し可能とする。
// 時間制限は協調的。候補の前後や長い走査の途中で確認する。外部関数や標準のソート中には止まらない。
// 最短例: ActiveQuerySelector s(n, 3, predict); auto r = s.select(ids); s.observe(ids[r.index_or(0)], y);
// ここで ids は非空の合法な質問列、y は実際にその質問を送って得た回答。
namespace active_query {

// 半開の整数帯を閉区間の対数確率で評価し、各帯の確率を返す O(K) 回の区間評価
template<std::size_t E, class LogMass>
auto integer_bands(const std::array<int, E>& edges, LogMass&& log_mass) {
    static_assert(E >= 2);
    std::array<double, E - 1> p{};
    for (std::size_t i = 0; i < p.size(); ++i) {
        assert(edges[i] < edges[i + 1]);
        p[i] = std::exp(static_cast<double>(log_mass(edges[i], edges[i + 1] - 1)));
    }
    return p;
}
}

template<class Model>
class ActiveQuerySelector {
    using Clock = std::chrono::steady_clock;
    using Size = std::size_t;
    static constexpr double neg_inf = -std::numeric_limits<double>::infinity();

public:
    // 相対予算の単位はマイクロ秒。絶対期限と併用すると早い方が有効。
    struct Options {
        std::optional<std::int64_t> time_limit_us = std::nullopt;
        Clock::time_point deadline = Clock::time_point::max();
    };

    // index は渡した候補列内の位置。質問番号そのものと区別する。
    struct Choice {
        Size index;
        double gain;   // 費用控除前の改善量
        double score;  // 意思決定では gain - cost、それ以外は gain

        // 候補位置・利得・費用控除後のスコアを出力する O(1)
        friend std::ostream& operator<<(std::ostream& os, const Choice& c) {
            return os << "{index=" << c.index << ", gain=" << c.gain << ", score=" << c.score << '}';
        }
    };

    // index は actions 内の位置。期待損失に過去の質問費用は含めない。
    struct Decision {
        Size index;
        double expected_loss;

        // 最終行動の位置と期待損失を出力する O(1)
        friend std::ostream& operator<<(std::ostream& os, const Decision& d) {
            return os << "{index=" << d.index << ", expected_loss=" << d.expected_loss << '}';
        }
    };

    // 期限内に完了した評価がなければ best は空。空候補は時間切れにしない。
    struct Result {
        std::optional<Choice> best;
        Size evaluated = 0;
        bool timed_out = false;

        // 完了候補があればその位置、なければ呼び出し側の代替位置を返す O(1)
        Size index_or(Size fallback) const { return best ? best->index : fallback; }

        // 最良候補（空なら none）・評価件数・時間切れの有無を出力する O(1)
        friend std::ostream& operator<<(std::ostream& os, const Result& r) {
            os << "best=";
            if (r.best) os << *r.best;
            else os << "none";
            return os << ", evaluated=" << r.evaluated << ", timed_out=" << (r.timed_out ? "true" : "false");
        }
    };

    struct PlanResult : Result {
        Size turns = 0;  // best の利得が何手先の値かを表す。完了候補がない場合は0

        // 選択結果に先読み手数を添えて出力する O(1)
        friend std::ostream& operator<<(std::ostream& os, const PlanResult& r) {
            return os << static_cast<const Result&>(r) << ", turns=" << r.turns;
        }
    };

    template<class Base>
    struct Screened : Base {
        Size screened = 0;  // 初回の粗評価が完了した候補数。evaluated は全仮説での精査完了数。

        // 返却した候補の値が標本だけから得た推定かを返す O(1)
        bool approximate() const { return this->best.has_value() && this->evaluated == 0; }

        // 選択結果に粗評価件数と、利得が推定値かどうかを添えて出力する O(1)
        friend std::ostream& operator<<(std::ostream& os, const Screened& r) {
            return os << static_cast<const Base&>(r) << ", screened=" << r.screened
                      << ", approximate=" << (r.approximate() ? "true" : "false");
        }
    };

    using ScreenedResult = Screened<Result>;
    using ScreenedPlanResult = Screened<PlanResult>;

private:
    static constexpr Options no_limit{};

    static void record(Result& r, Size i, double gain, double cost = 0) {
        gain = std::max(0.0, gain);
        const double score = gain - cost;
        if (!r.best || score > r.best->score || (score == r.best->score && i < r.best->index))
            r.best = Choice{i, gain, score};
        ++r.evaluated;
    }

    static constexpr PlanResult expired_plan{Result{std::nullopt, 0, true}, 0};

    struct Budget {
        Clock::time_point end;
        mutable bool stopped = false;

        Budget(const Options& opt) : end(opt.deadline) {
            constexpr auto unlimited = std::numeric_limits<std::int64_t>::max();
            const auto limit = opt.time_limit_us.value_or(unlimited);
            assert(limit >= 0);
            if (limit == unlimited) return;
            const auto now = Clock::now();
            const auto left = std::chrono::duration_cast<std::chrono::microseconds>(
                Clock::time_point::max() - now);
            if (limit <= left.count())
                end = std::min(end, now + std::chrono::microseconds(limit));
        }

        // 期限を過ぎたら後続の走査を止め、候補の採用前に必ず確認する。
        bool expired() const {
            if (end == Clock::time_point::max()) return false;
            stopped = stopped || Clock::now() >= end;
            return stopped;
        }

        // 小さな行は呼び出し元の仮説走査で確認し、大きな行の内部でも中断する。
        template<Size Stride = 32, class F>
        void loop(Size n, F&& f) const {
            if (stopped) return;
            if (n <= Stride || end == Clock::time_point::max()) {
                for (Size i = 0; i < n; ++i) f(i);
            } else {
                for (Size first = 0; first < n; first += Stride) {
                    if (expired()) return;
                    const Size last = std::min(first + Stride, n);
                    for (Size i = first; i < last; ++i) f(i);
                }
            }
        }

        // 先頭 limit 件だけを残す場合は、候補を分割するだけで整列を省く。
        template<class Rows, class Before>
        void order(Rows& rows, Before before, Size limit = 0) const {
            if (expired()) return;
            if (limit) {
                std::nth_element(rows.begin(), rows.begin() + static_cast<std::ptrdiff_t>(limit), rows.end(), before);
                rows.resize(limit);
            } else std::sort(rows.begin(), rows.end(), before);
        }

        // 回答別の集計を初期値に戻す。大きな配列では途中でも期限を確認する。
        template<class Row>
        void fill_zero(Row& row) const {
            loop(row.size(), [&](Size i) { row[i] = {}; });
        }
    };

    Size k_;
    Model model_;
    std::vector<double> weights_, logs_, pending_;
    bool hidden_ = false;  // 対数上は可能でも、表示重みが0に丸められた仮説があるか
    std::vector<Size> active_;  // 全員が正なら空。選択では表示重みが0の仮説を省く。

    // 期待値の和と、加算で失った下位の桁。
    using Sum = std::pair<double, double>;

    template<class Queries>
    using QueryAt = std::remove_reference_t<decltype(std::declval<const Queries&>()[std::declval<Size&>()])>;

    template<class Query>
    using Prediction = std::remove_cvref_t<std::invoke_result_t<const Model&, Size&, const Query&>>;

    Size hypothesis(Size i) const { return active_.empty() ? i : active_[i]; }

    static Sum split_sum(double a, double b) {
        const double sum = a + b;
        const double part = sum - a;
        return {sum, (a - (sum - part)) + (b - part)};
    }

    // 加算で消えた下位の桁を保持する。比較には上位・下位の順で使える。
    static void add(Sum& sum, double x) {
        const auto [high, error] = split_sum(sum.first, x);
        sum = split_sum(high, sum.second + error);
    }

    static double entropy_term(double p) {
        return p > 0 ? -p * std::log2(p) : 0;
    }

    // 合計は最大値でスケールした後の1以上の値。正規化と有効添字の更新を一緒に行う。
    void normalize(double sum, bool sparse = false) {
        const double inv = 1.0 / sum;
        hidden_ = false;
        if (sparse) {
            // 更新前に全ての可能な仮説が一覧にあったので、その場で残ったものを詰める。
            Size live = 0;
            for (Size h : active_) {
                if ((weights_[h] *= inv) > 0) active_[live++] = h;
                else if (logs_[h] != neg_inf) hidden_ = true;
            }
            active_.resize(live);
            return;
        }
        for (double& w : weights_) w *= inv;
        active_.clear();
        if (std::ranges::find(weights_, 0.0) == weights_.end()) return;
        for (Size h = 0; h < weights_.size(); ++h) {
            if (weights_[h] > 0) active_.push_back(h);
            else if (logs_[h] != neg_inf) hidden_ = true;
        }
    }

    Size count() const { return active_.empty() ? weights_.size() : active_.size(); }

    template<class F>
    void each(const Budget& b, F&& f) const {
        if (active_.empty())
            b.loop(weights_.size(), [&](Size h) { f(h, h, weights_[h]); });
        else
            b.loop(active_.size(), [&](Size i) { f(i, active_[i], weights_[active_[i]]); });
    }

    double binary_probability(double p) const {
        assert(k_ == 2 && p >= 0 && p <= 1);
        return p;
    }

    // 予測の型をコンパイル時に区別する。確定回答なら該当する箱だけを訪問する。
    template<class P, class F>
    void outcomes(const P& pred, const Budget& b, F&& f) const {
        if constexpr (std::integral<P>) {
            const Size y = static_cast<Size>(pred);
            assert(y < k_);
            f(y, 1.0);
        } else if constexpr (std::floating_point<P>) {
            const double p = binary_probability(static_cast<double>(pred));
            f(0, 1 - p);
            f(1, p);
        } else {
            // 診断用の総和はリリースビルドで計算しない。
#ifndef NDEBUG
            double sum = 0;
#endif
            Size answers = k_;
            if constexpr (requires { std::ranges::size(pred); }) answers = static_cast<Size>(std::ranges::size(pred));
            assert(answers == k_);
            b.loop(answers, [&](Size y) {
                const double p = static_cast<double>(pred[y]);
                assert(p >= 0 && p <= 1);
#ifndef NDEBUG
                sum += p;
#endif
                f(y, p);
            });
            assert(b.stopped || std::abs(sum - 1) <= 1e-6);
        }
    }

    // 二値確率は固定長、他の予測は必要な回答数だけ集計領域を確保する。
    template<class P>
    static auto answer_bins(Size n) {
        if constexpr (std::floating_point<P>) return std::array<double, 2>{};
        else return std::vector<double>(n);
    }

    static constexpr auto zero = [](const auto&...) { return 0.0; };

    template<class Queries, class Prepare, class Cost = decltype(zero)>
    Result run(const Queries& queries, const Budget& b, Prepare prepare, Cost& cost = zero) const {
        Result result;
        const Size n = std::ranges::size(queries);
        if (n == 0) return result;
        // 前計算から費用の取得までを計時し、完了した候補だけを元の位置で記録する。
        auto scan = [&](auto evaluate) {
            // 利得と費用がともに既知の0なら、全候補の同点が確定する。
            if constexpr (std::is_same_v<const decltype(evaluate), decltype(zero)> &&
                          std::is_same_v<const Cost, decltype(zero)>) {
                if (b.expired()) return;
                result = {Choice{0, 0, 0}, n, false};
                return;
            }
            for (Size i = 0; i != n; ++i) {
                if (b.expired()) return;
                const auto& q = queries[i];
                const double gain = evaluate(q);
                if (b.stopped) return;
                const double fee = static_cast<double>(cost(q));
                assert(std::isfinite(fee));
                if (b.expired()) return;
                record(result, i, gain, fee);
            }
        };
        if (!b.expired()) {
            if (count() == 1 || k_ == 1) scan(zero);
            else prepare(b, scan);
        }
        result.timed_out = b.stopped;
        return result;
    }

    using Point = std::pair<Size, double>;

    template<class Query>
    double information(const Query& q, const Budget& b, std::vector<double>& mass,
                       std::span<const Point> sample = {}) const {
        using P = Prediction<Query>;
        // 確定回答の加算先を4組に分け、同じ回答が続くときの依存を短くする。
        constexpr Size lanes = std::integral<P> ? 4 : 1;
        assert(k_ <= mass.max_size() / lanes);
        // 回答の混合分布と、各仮説を知っても残る測定ノイズを同じ走査で集計する。
        if (mass.empty()) mass.resize(k_ * lanes);
        else b.fill_zero(mass);
        double noise = 0;
        auto contribute = [&](Size i, Size h, double w) {
            double local = 0;
            outcomes(model_(h, q), b, [&](Size y, double p) {
                mass[y * lanes + (i % lanes)] += w * p;
                if constexpr (!std::integral<P>)
                    local += entropy_term(p);
            });
            if constexpr (!std::integral<P>) noise += w * local;
        };
        if (sample.empty()) each(b, contribute);
        else b.loop(sample.size(), [&](Size i) { contribute(i, sample[i].first, sample[i].second); });
        double mixture = 0;
        b.loop(k_, [&](Size y) {
            double total = 0;
            for (Size j = 0; j < lanes; ++j) total += mass[y * lanes + j];
            mixture += entropy_term(total);
        });
        return std::max(0.0, mixture - noise);
    }

    // 大きい重みはそのまま取り、残りの累積質量を等分して各区間から独立に1個引く。
    template<class Rng>
    auto sample(Size size, Rng& rng, const Budget& b) const {
        const double unit = 1.0 / static_cast<double>(size);
        Size slots = size, last = 0;
        double tail = 0;
        each(b, [&](Size, Size h, double w) {
            if (w > unit) --slots;
            else { tail += w; last = h; }
        });

        // 尾部の総和は直接求める。重い仮説の重みを1から引くと微小な尾部が消える。
        const double step = slots ? tail / static_cast<double>(slots) : 0;
        std::vector<Point> points;
        points.reserve(size);
        Size j = 0;
        auto draw = [&] { return (static_cast<double>(j) + std::generate_canonical<double, 53>(rng)) * step; };
        double next = draw(), cumulative = 0;
        each(b, [&](Size, Size h, double w) {
            if (w > unit) points.emplace_back(h, w);
            else {
                cumulative += w;
                while (j < slots && (next < cumulative || h == last)) {
                    points.emplace_back(h, step);
                    if (++j < slots) next = draw();
                    if ((j & 255) == 0 && b.expired()) return;
                }
            }
        });
        return points;
    }

    template<class Scan>
    void scan_information(const Budget& b, Scan scan) const {
        std::vector<double> mass;
        scan([&](const auto& q) { return information(q, b, mass); });
    }

    template<class Label>
    using LabelId = std::remove_cvref_t<std::invoke_result_t<Label&, Size&>>;

    // 正の重みを持つ仮説の整数ラベルを、値の昇順の連番に写す。
    template<class Label>
    std::pair<std::vector<Size>, Size> label_groups(Label& label, const Budget& b,
                                                   std::vector<LabelId<Label>>* names = nullptr) const {
        using Id = LabelId<Label>;
        static_assert(std::integral<Id>);
        std::vector<std::pair<Id, Size>> order(count());
        Id lo = std::numeric_limits<Id>::max(), hi = std::numeric_limits<Id>::lowest();
        bool sorted = true;
        each(b, [&](Size i, Size h, double) {
            const Id id = label(h);
            order[i] = {id, i};
            if (id < hi) sorted = false;
            lo = std::min(lo, id);
            hi = std::max(hi, id);
        });
        if (b.stopped) return {{}, 0};
        if (lo == hi) {
            if (names) names->push_back(lo);
            return {{}, 1};
        }
        std::vector<Size> group(count());
        Size g = 0;
        if (!sorted) {
            // ラベル幅が有効仮説数以内なら出現表の累積和で連番を作る。
            using U = std::make_unsigned_t<decltype(+lo)>;
            auto offset = [lo](Id x) { return static_cast<U>(x) - static_cast<U>(lo); };
            const U width = offset(hi);
            if (width < count()) {
                std::vector<Size> rank(static_cast<Size>(width) + 1);
                b.loop(count(), [&](Size i) {
                    group[i] = static_cast<Size>(offset(order[i].first));
                    rank[group[i]] = 1;
                });
                b.loop(rank.size(), [&](Size i) { g += rank[i]; rank[i] = g; });
                if (names) names->resize(g);
                b.loop(count(), [&](Size i) {
                    group[i] = rank[group[i]] - 1;
                    if (names) (*names)[group[i]] = order[i].first;
                });
                return {std::move(group), g};
            }
            b.order(order, [](const auto& a, const auto& c) { return a.first < c.first; });
        }
        b.loop(count(), [&](Size j) {
            if (j == 0 || order[j].first != order[j - 1].first) {
                ++g;
                if (names) names->push_back(order[j].first);
            }
            group[order[j].second] = g - 1;
        });
        return {std::move(group), g};
    }

    Size most_likely(const Budget& b) const {
        Size best = hypothesis(0);
        each(b, [&](Size, Size h, double w) { if (w > weights_[best]) best = h; });
        return best;
    }

    template<bool Accuracy, class Queries, class Label>
    Result labels(const Queries& queries, Label& label, const Options& opt) const {
        return run(queries, opt, [&](const Budget& b, auto scan) {
            auto [group, g] = label_groups(label, b);
            if (b.stopped) return;
            if (g == 1) { scan(zero); return; }
            if (g == count()) {
                if constexpr (!Accuracy) scan_information(b, scan);
                else {
                    // 1ラベル1仮説なら回答ごとの最大値を直接集計できる。
                    auto highest = answer_bins<Prediction<QueryAt<Queries>>>(k_);
                    const Size leader = most_likely(b);
                    const double peak = weights_[leader];
                    scan([&](const auto& q) {
                        each(b, [&](Size, Size h, double w) {
                            if (h == leader) return;
                            outcomes(model_(h, q), b, [&](Size y, double p) {
                                highest[y] = std::max(highest[y], w * p);
                            });
                        });
                        Size h = leader;
                        outcomes(model_(h, q), b, [&](Size y, double p) {
                            highest[y] = std::max(0.0, highest[y] - peak * p);
                        });
                        double gain = 0;
                        // 集計値を取り出すと同時に、次の質問用に0に戻す。
                        b.loop(highest.size(), [&](Size y) { gain += std::exchange(highest[y], 0.0); });
                        return gain;
                    });
                }
                return;
            }
            assert(g <= std::vector<double>().max_size() / k_);
            // 回答別の集計は同時確率表と分け、利得を読み出すときに初期化する。
            std::vector<double> prior(g), joint(g * k_), marginal(k_);
            // 同じラベルを持つ仮説の重みをまとめ、各質問で使う行の先頭位置も覚える。
            each(b, [&](Size i, Size, double w) {
                prior[group[i]] += w;
                group[i] *= k_;
            });
            double baseline = 0;
            Size leader = 0;
            b.loop(g, [&](Size z) {
                if constexpr (Accuracy) {
                    if (prior[z] > prior[leader]) leader = z;
                }
                else baseline += entropy_term(prior[z]);
            });

            // 同じラベルでも予測が異なるので、まず同時確率表にまとめる。
            scan([&](const auto& q) {
                b.fill_zero(joint);
                each(b, [&](Size i, Size h, double w) {
                    double* row = joint.data() + group[i];
                    outcomes(model_(h, q), b, [&](Size y, double p) { row[y] += w * p; });
                });
                // 正答率は回答別の最多質量、相互情報量は H(Z)+H(Y)-H(Z,Y)。
                double gain = baseline;
                b.loop(g, [&](Size z) {
                    b.loop(k_, [&](Size y) {
                        const double p = joint[z * k_ + y];
                        if constexpr (Accuracy) marginal[y] = std::max(marginal[y], p);
                        else {
                            marginal[y] += p;
                            gain -= entropy_term(p);
                        }
                    });
                });
                b.loop(k_, [&](Size y) {
                    if constexpr (Accuracy) gain += marginal[y] - joint[leader * k_ + y];
                    else gain += entropy_term(marginal[y]);
                    marginal[y] = 0;
                });
                return gain;
            });
        });
    }

    // 1問の情報利得で候補を絞る。途中で期限に達しても標本上の最良候補は残す。
    template<class Queries, class Rng>
    auto shortlist(const Queries& queries, Size samples, Size finalists, Rng& rng,
                   const Budget& b, ScreenedResult& result, bool planning = false) const {
        const Size n = std::ranges::size(queries);
        using Key = std::pair<double, Size>;
        std::vector<Key> top;
        if (b.expired()) return top;
        // 予測回数を増やさず、候補が多いときだけ有望な約1/4に標本を追加配分する。
        const bool two_stages = samples >= 4 && samples <= (count() - 1) / 2 && n / 4 > finalists;
        const Size keep = two_stages ? n / 4 : finalists;
        std::vector<Point> points;
        if (samples < count()) points = sample(two_stages ? samples / 2 : samples, rng, b);
        std::vector<double> mass;
        auto estimate = [&](Size i) {
            if (!points.empty() && points.front().first == points.back().first) return 0.0;
            return information(queries[i], b, mass, points);
        };

        // 初回に完了した候補は即座に返却可能にし、次段に残す候補だけヒープで保持する。
        top.reserve(keep);
        for (Size i = 0; i < n; ++i) {
            if (b.expired()) return top;
            const double gain = estimate(i);
            if (b.expired()) return top;
            if (!result.best || gain > result.best->gain) result.best = Choice{i, gain, gain};
            ++result.screened;
            const Key key{-gain, i};
            if (top.size() == keep) {
                if (key >= top.front()) continue;
                std::pop_heap(top.begin(), top.end());
                top.pop_back();
            }
            top.push_back(key);
            std::push_heap(top.begin(), top.end());
        }

        // 再評価は新しい共通標本を使い、精度が違う段階同士の利得を比較しない。
        if (two_stages) {
            points = sample(2 * samples, rng, b);
            for (auto& key : top) {
                if (b.expired()) return top;
                key.first = -estimate(key.second);
            }
            if (b.expired()) return top;
            b.order(top, std::less<>(), finalists);
            if (b.expired()) return top;
            const auto& [score, index] = *std::min_element(top.begin(), top.end());
            if (b.expired()) return top;
            result.best = Choice{index, -score, -score};
        }
        // 精査は有望な順、先読みは同点を元の位置で解決できるよう添字順に並べる。
        b.order(top, [planning](const Key& a, const Key& c) { return planning ? a.second < c.second : a < c; });
        return top;
    }

    // 基準行動より有利な仮説がある行動だけを各行の先頭に詰め、元の行幅を保つ。
    Size useful_columns(std::vector<double>& delta, Size width, Size best, const Budget& b) const {
        const Size m = count();
        auto useful = [&](Size j) {
            if (j == best) return false;
            for (Size i = 0; i < m; ++i) {
                if ((i & 255) == 0 && b.expired()) return false;
                if (delta[i * width + j] > 0) return true;
            }
            return false;
        };
        // 先頭側の空きを後ろから埋め、移動する列数を抑える。
        Size end = width;
        for (Size j = 0; j < end && !b.stopped; ++j) {
            if (useful(j)) continue;
            do { --end; } while (j < end && !b.stopped && !useful(end));
            if (j < end) b.loop(m, [&](Size i) { delta[i * width + j] = delta[i * width + end]; });
        }
        return end;
    }

    // 各行動の期待損失を補償付きで加算する。先読み時だけ各行を保存する。
    template<class Actions, class Loss, class Save>
    Decision best_action(const Actions& actions, Loss& loss, const Budget& b, Save save) const {
        const Size a = std::ranges::size(actions);
        assert(a > 0);
        std::vector<Sum> risk(a);
        double total = 0;
        each(b, [&](Size i, Size h, double w) {
            total += w;
            b.loop(a, [&](Size j) {
                const double x = static_cast<double>(loss(actions[j], h));
                assert(std::isfinite(x));
                save(i, j, x);
                add(risk[j], w * x);
            });
        });
        Size best = 0;
        b.loop(a, [&](Size j) { if (risk[j] < risk[best]) best = j; });
        return {best, b.stopped ? 0 : risk[best].first / total};
    }

    struct Target {
        std::vector<double> values;
        Size pivot = 0;
        bool varies = false;
        double origin = 0, offset = 0;

        double centered(Size i) const { return (values[i] - origin) - offset; }
    };

    // 最大重みの仮説を原点とし、大きな共通項を除いて平均を求める。
    template<class Value>
    Target target_values(Value& value, const Budget& b) const {
        Target x{std::vector<double>(count())};
        double peak = 0;
        each(b, [&](Size i, Size h, double w) {
            const double v = x.values[i] = static_cast<double>(value(h));
            assert(std::isfinite(v));
            if (v != x.values.front()) x.varies = true;
            if (w > peak) { peak = w; x.pivot = i; }
        });
        if (!x.varies || b.stopped) return x;
        x.origin = x.values[x.pivot];
        double total = 0;
        each(b, [&](Size i, Size, double w) {
            x.offset += w * (x.values[i] - x.origin);
            total += w;
        });
        if (!b.stopped) x.offset /= total;
        return x;
    }

    // 予測は質問と有効仮説の組ごとに1回。正答率の探索だけラベル順に格納する。
    template<class T, class Queries, class Store>
    auto predictions(const Queries& queries, const Budget& b, Size columns,
                     std::span<const Size> slot, Store store) const {
        const Size m = count();
        assert(columns <= std::vector<T>().max_size() / m);
        std::vector<std::vector<T>> table;
        const Size n = std::ranges::size(queries);
        for (Size q = 0; q != n; ++q) {
            if (b.expired()) break;
            auto& row = table.emplace_back(m * columns);
            const auto& query = queries[q];
            each(b, [&](Size i, Size h, double) {
                outcomes(model_(h, query), b, [&](Size y, double prob) {
                    store(q, row, slot.empty() ? i : slot[i], y, prob);
                });
            });
        }
        return table;
    }

    // 期限があれば反復深化する。次の深さの候補が1件完了するまでは浅い解を保持する。
    template<class Evaluate>
    static void search_depths(const Budget& b, Size n, Size turns, PlanResult& result, Evaluate evaluate) {
        for (Size depth = b.end == Clock::time_point::max() ? turns : 1; depth <= turns; ++depth) {
            const Size first = result.index_or(0);
            for (Size i = 0; i < n; ++i) {
                const Size q = i == 0 ? first : (i == first ? 0 : i);
                const auto [gain, fee] = evaluate(q, depth);
                if (b.expired()) { result.timed_out = true; return; }
                if (result.turns != depth) result = {Result{}, depth};
                record(result, q, gain, fee);
                // 全問を使えば観測集合と総費用は共通なので、元の先頭を返せる。
                if (depth == n) {
                    result.best->index = 0;
                    result.evaluated = n;
                    return;
                }
            }
        }
    }

    struct Payoff {
        double gain = 0, fee = 0;
        double score() const { return gain - fee; }
    };

    template<bool Information = false, class Queries, class One, class Prepare, class Cost = decltype(zero)>
    PlanResult plan(const Queries& queries, Size turns, const Options& opt, One one, Prepare prepare,
                    Cost& cost = zero, bool trivial = false) const {
        assert(turns > 0);
        const Size n = std::ranges::size(queries);
        turns = std::min(turns, n);
        if (turns <= 1) {
            const auto r = one();
            return {r, r.best ? turns : 0};
        }
        Budget b(opt);
        PlanResult result;
        if (b.expired()) return expired_plan;

        // 仮説が途中で確定した後に必要なのは、未使用のうち最も安い質問だけ。
        // すでに使った質問を除いても、安い順に turns 件あれば必ず足りる。
        std::vector<char> used(n);
        std::vector<double> fees;
        std::vector<Size> cheap;
        constexpr bool paid = !std::is_same_v<const Cost, decltype(zero)>;
        if constexpr (paid) {
            fees.resize(n);
            cheap.resize(n);
            b.loop(n, [&](Size q) {
                const auto& query = queries[q];
                fees[q] = static_cast<double>(cost(query));
                assert(std::isfinite(fees[q]));
                cheap[q] = q;
            });
            auto less = [&](Size i, Size j) {
                return fees[i] != fees[j] ? fees[i] < fees[j] : i < j;
            };
            if (turns < n) b.order(cheap, less, turns);
            b.order(cheap, less);
            if (b.expired()) return expired_plan;
        }
        auto cheapest = [&](Size left) {
            double fee = 0;
            for (Size j : cheap) {
                if (used[j]) continue;
                fee += fees[j];
                if (--left == 0) break;
            }
            return fee;
        };
        auto fixed_plan = [&]() -> PlanResult {
            const Size first = cheap.empty() ? 0 : std::ranges::min(cheap);
            const double fee = cheapest(turns);
            if (b.expired()) return expired_plan;
            return {Result{Choice{first, 0, -fee}, n, false}, turns};
        };
        if (k_ == 1 || count() == 1 || trivial) return fixed_plan();

        // 目的関数に必要な値と予測を先に保存し、探索中は利用者の関数を呼び出さない。
        constexpr bool fixed = std::integral<Prediction<QueryAt<Queries>>>;
        using Entry = std::conditional_t<fixed, Size, double>;
        const Size m = count();
        std::vector<double> prior(m);
        each(b, [&](Size i, Size, double w) { prior[i] = w; });
        // 仮説全体または仮説に一対一で対応するラベルなら、同じ情報量の式を使う。
        bool unique = true;
        auto leaf = prepare(b, prior, trivial, unique);
        if (b.expired()) return expired_plan;
        if (trivial) return fixed_plan();
        std::vector<char> informative(n);
        Size zeros = 0;

        // 仮説全体の情報利得なら、質問ごとに測定ノイズのエントロピーを前計算する。
        // 微小な事前確率があると引き算で利得を失い得るので、葉で確率比を直接使う。
        const bool cached = Information && !fixed && unique && std::ranges::min(prior) >= 0x1p-32;
        std::vector<std::vector<double>> noise(cached ? n : 0);
        const auto table = predictions<Entry>(queries, b, fixed ? 1 : k_, {},
            [&](Size q, auto& row, Size i, Size y, double p) {
                if constexpr (fixed) {
                    row[i] = y;
                    informative[q] |= y != row[0];
                } else {
                    zeros += p == 0;
                    row[y * m + i] = p;
                    informative[q] |= p != row[y * m];
                    if (cached) {
                        if (noise[q].empty()) noise[q].resize(m);
                        noise[q][i] += entropy_term(p);
                    }
                }
            });
        if (b.expired()) return expired_plan;
        if (std::ranges::find(informative, 1) == informative.end()) return fixed_plan();

        // 確定回答では添字、密な分布では確率、疎な分布では正の項の添字と確率を持つ。
        auto search = [&]<class T>(std::vector<T> root) {
            using Branch = std::span<const T>;
            constexpr bool dense = std::floating_point<T>;
            // 情報量は事前重みを枝に含める。二乗誤差と損失は偏差や損失差に織り込んである。
            auto initial = [&](Size i) { return Information ? prior[i] : 1.0; };
            b.loop(m, [&](Size i) {
                if constexpr (fixed) root[i] = i;
                else if constexpr (dense) root[i] = initial(i);
                else root[i] = {i, initial(i)};
            });
            auto item = [&](Branch node, Size j) {
                if constexpr (fixed) return std::pair{node[j], initial(node[j])};
                else if constexpr (dense) return std::pair{j, node[j]};
                else return node[j];
            };

            // 末端では at(j) から仮説番号と重みを読み、子の配列を作らずに集計できる。
            auto finish = [&](Size size, auto at) {
                if (!Information || !unique) return leaf(size, at);
                double p = 0;
                b.template loop<256>(size, [&](Size j) { p += at(j).second; });
                if (fixed || cached || p == 0) return entropy_term(p);
                // 微小な事前確率を含む場合だけ、確率比で情報利得を直接求める。
                const double log_p = std::log2(p);
                double gain = 0;
                b.template loop<256>(size, [&](Size j) {
                    const auto [i, prob] = at(j);
                    if (prob > 0) gain += prob * (std::log2(prob / prior[i]) - log_p);
                });
                return gain;
            };

            // 内部節点では同じ深さの領域を再利用する。密な場合は全仮説を連続配置する。
            std::vector<std::vector<std::vector<T>>> bins(dense ? 0 : turns);
            auto work = dense ? std::make_unique_for_overwrite<double[]>((turns - 1) * m) : nullptr;
            std::vector<double> answers(Information && fixed && unique ? k_ : 0);
            auto evaluate = [&](auto&& self, Size q, Size left, Branch node,
                                double mass, bool all) -> Payoff {
                if (b.expired()) return {};
                // 確定回答の情報量は末端で回答別の重みだけを集めればよい。
                if constexpr (Information && fixed) {
                    if (unique && left == 1 && informative[q]) {
                        b.template loop<256>(node.size(), [&](Size j) {
                            const Size i = node[j];
                            answers[table[q][i]] += prior[i];
                        });
                        double gain = 0;
                        b.loop(k_, [&](Size y) { gain += entropy_term(std::exchange(answers[y], 0.0)); });
                        return {gain, 0};
                    }
                }
                used[q] = 1;
                Payoff value{0, paid ? mass * fees[q] : 0};
                auto follow = [&](Branch child, double p) {
                    if (left == 1 || child.size() == 1) {
                        // 無情報の質問だけを通った場合は根の分布が残る。
                        if (child.data() != root.data())
                            value.gain += finish(child.size(), [&](Size i) { return item(child, i); });
                        if (paid && left > 1) value.fee += p * cheapest(left - 1);
                        return;
                    }
                    // 回答を得てから次の質問を決める。費用込みの値が負でも指定問数を使う。
                    Payoff best{0, std::numeric_limits<double>::infinity()};
                    for (Size j = 0; j < n; ++j) {
                        if (used[j]) continue;
                        const auto candidate = self(self, j, left - 1, child, p, all);
                        if (candidate.score() > best.score()) best = candidate;
                        if (all || b.stopped) break;
                    }
                    value.gain += best.gain;
                    value.fee += best.fee;
                };

                // 全仮説で予測が同じなら重みは変わらない。無意味な分岐と丸め誤差を避ける。
                if (!informative[q]) {
                    follow(node, mass);
                } else if constexpr (!dense) {
                    // 回答別に分配し、確率が0になった仮説は以後の探索から除く。
                    auto& groups = bins[left - 1];
                    groups.resize(k_);
                    const auto& row = table[q];
                    b.loop(node.size(), [&](Size j) {
                        const auto [i, w] = item(node, j);
                        if constexpr (fixed) groups[row[i]].push_back(i);
                        else {
                            if (cached) value.gain -= w * noise[q][i];
                            b.loop(k_, [&](Size y) {
                                const double prob = w * row[y * m + i];
                                if (prob > 0) groups[y].emplace_back(i, prob);
                            });
                        }
                    });
                    b.loop(k_, [&](Size y) {
                        auto& child = groups[y];
                        if (child.empty()) return;
                        double p = 0;
                        // この枝の確率を別に求めるのは、以降の質問費用に掛けるときだけ。
                        if (paid && left > 1) b.loop(child.size(), [&](Size j) {
                            const auto [i, prob] = item(child, j);
                            p += prior[i] * prob;
                        });
                        follow(child, p);
                        child.clear();
                    });
                } else {
                    // 回答ごとに連続する1行を読む。最後の1問は積を作業領域に書かず直接集計する。
                    double* next = left > 1 ? work.get() + (left - 2) * m : nullptr;
                    if (cached) b.template loop<256>(m, [&](Size i) { value.gain -= node[i] * noise[q][i]; });
                    b.loop(k_, [&](Size y) {
                        const double* row = table[q].data() + y * m;
                        if (!next) {
                            value.gain += finish(m, [&](Size i) { return std::pair{i, node[i] * row[i]}; });
                            return;
                        }
                        double p = 0;
                        b.template loop<256>(m, [&](Size i) {
                            next[i] = node[i] * row[i];
                            p += Information ? next[i] : prior[i] * next[i];
                        });
                        if (p > 0) follow({next, m}, p);
                    });
                }
                used[q] = 0;
                return value;
            };
            search_depths(b, n, turns, result, [&](Size q, Size depth) {
                return evaluate(evaluate, q, depth, root, 1, depth == n);
            });
        };
        // 添字と確率の組は確率単体の約2倍。半分以上が0なら、残る仮説だけをたどる。
        if constexpr (fixed) search(std::vector<Size>(m));
        else if (zeros >= (n * k_ * m + 1) / 2) search(std::vector<std::pair<Size, double>>(m));
        else search(std::vector<double>(m));
        return result;
    }

public:
    // 等重みの n 個の仮説と k 種類の回答で初期化する O(N)
    ActiveQuerySelector(Size hypothesis_count, Size answer_count, Model model)
        : k_(answer_count), model_(std::move(model)),
          weights_(hypothesis_count, 1.0 / static_cast<double>(hypothesis_count)), logs_(hypothesis_count, 0) {
        assert(hypothesis_count > 0 && answer_count > 0);
    }

    // 非負の重みを所有して初期化する O(N)
    template<std::ranges::sized_range Weights>
    ActiveQuerySelector(const Weights& weights, Size answer_count, Model model)
        : k_(answer_count), model_(std::move(model)) {
        assert(answer_count > 0);
        reset(weights);
    }

    // 現在の正規化重みを参照する（次の更新・resetまで有効） O(1)
    std::span<const double> weights() const { return weights_; }

    // 重みを入れ替える。仮説数の変更にも対応する O(N)
    template<std::ranges::sized_range Weights>
    void reset(const Weights& weights) {
        const Size n = std::ranges::size(weights);
        assert(n > 0);
        // 自身のビュー（部分列を含む）も、コピーを終えてから旧配列を更新する。
        logs_.resize(n);
        Size i = 0;
        double peak = 0;
        for (double w : weights) {
            assert(w >= 0 && std::isfinite(w));
            logs_[i++] = w;
            peak = std::max(peak, w);
        }
        assert(peak > 0);
        weights_.resize(n);
        // 一様事前分布は対数を個別に計算せず初期化できる。
        if (std::ranges::all_of(logs_, [peak](double w) { return w == peak; })) {
            std::fill(weights_.begin(), weights_.end(), 1.0 / static_cast<double>(n));
            std::fill(logs_.begin(), logs_.end(), 0.0);
            hidden_ = false;
            active_.clear();
            return;
        }
        const double log_peak = std::log(peak);
        double sum = 0;
        // 最大値で割って総和のオーバーフローを防ぎ、対数側には極小仮説も残す。
        for (Size h = 0; h < n; ++h) {
            const double w = logs_[h];
            weights_[h] = w / peak;
            logs_[h] = weights_[h] >= std::numeric_limits<double>::min()
                       ? std::log(weights_[h]) : (w > 0 ? std::log(w) - log_peak : neg_inf);
            sum += weights_[h];
        }
        normalize(sum);
    }

    // 現在の重みで期待損失が最小の行動を選ぶ。actions は非空、同点は先頭優先 O(NA)
    template<class Actions, class Loss>
    Decision decide(const Actions& actions, Loss&& loss) const {
        return best_action(actions, loss, Budget(no_limit), [](Size, Size, double) {});
    }

    // 現在の重みが最大の仮説の添字を返す。同点は先頭優先 O(N)
    Size most_likely_hypothesis() const { return most_likely(Budget(no_limit)); }

    // 同じ整数ラベルの確率を合算し、最多のラベル値を返す。同点は小さい値を優先 O(N log N)
    template<class Label>
    LabelId<Label> most_likely_label(Label&& label) const {
        const Budget b(no_limit);
        std::vector<LabelId<Label>> names;
        const auto [slot, g] = label_groups(label, b, &names);
        if (g == 1) return names[0];
        std::vector<double> mass(g);
        each(b, [&](Size i, Size, double w) { mass[slot[i]] += w; });
        // 同点なら小さいラベルを優先する。
        Size best = 0;
        for (Size j = 1; j < g; ++j)
            if (mass[j] > mass[best]) best = j;
        return names[best];
    }

    // 二乗誤差を最小にする実数の推定値（重み付き平均）を返す O(N)
    template<class Value>
    double mean(Value&& value) const {
        Sum sum{};
        double total = 0;
        each(Budget(no_limit), [&](Size, Size h, double w) {
            const double x = static_cast<double>(value(h));
            assert(std::isfinite(x));
            add(sum, w * x);
            total += w;
        });
        return sum.first / total;
    }

    // 質問に対して回答 y を得る確率を添字 y に格納して返す。確定 O(N+K)、確率列 O(NK)
    template<class Query>
    std::vector<double> answer_probabilities(const Query& query) const {
        const Budget b(no_limit);
        std::vector<double> mass(k_);
        each(b, [&](Size, Size h, double w) {
            outcomes(model_(h, query), b, [&](Size y, double p) { mass[y] += w * p; });
        });
        return mass;
    }

    // 仮説全体の期待情報利得を最大化する。確定 O(Q(N+K))、確率列 O(QNK)
    template<class Queries>
    Result select(const Queries& queries, const Options& opt = no_limit) const {
        return run(queries, opt, [&](const Budget& b, auto scan) {
            scan_information(b, scan);
        });
    }

    // 候補順と乱数器を固定すれば、期限なしでは再現可能。精査前の終了では approximate() が真になる場合がある。
    // 共通標本で粗評価し上位F問を精査する。粗評価の予測は合計Q×S回以下。密な予測で O(N+QSK+Q log Q+FNK)
    template<class Queries, std::uniform_random_bit_generator Rng>
    ScreenedResult select_screened(const Queries& queries, Size samples, Size finalists,
                                   Rng& rng, const Options& opt = no_limit) const {
        const Size n = std::ranges::size(queries);
        assert(samples > 0 && finalists > 0);
        if (k_ == 1 || samples >= count() || finalists >= n)
            return {select(queries, opt), 0};

        Budget b(opt);
        ScreenedResult result;
        const auto top = shortlist(queries, samples, finalists, rng, b, result);
        std::vector<double> mass;
        for (const auto& key : top) {
            if (b.expired()) break;
            const double gain = information(queries[key.second], b, mass);
            if (b.expired()) break;
            if (result.evaluated == 0) result.best.reset();
            record(result, key.second, gain);
        }
        result.timed_out = b.stopped;
        return result;
    }

    // 整数ラベルの情報利得を最大化する。準備は昇順・狭い値域で O(N)、最悪 O(N log N)。密な評価 O(QK(N+G))
    template<class Queries, class Label>
    Result select_for_target(const Queries& queries, Label&& label, const Options& opt = no_limit) const {
        return labels<false>(queries, label, opt);
    }

    // ラベルの期待正答率の増分を最大化する。準備は昇順・狭い値域で O(N)、最悪 O(N log N)。密な評価 O(QK(N+G))
    template<class Queries, class Label>
    Result select_for_accuracy(const Queries& queries, Label&& label, const Options& opt = no_limit) const {
        return labels<true>(queries, label, opt);
    }

    // 期限到達時は完了候補のある最も深い段階を返す。turnsは正、同じ候補位置は再使用しない。
    // D=min(turns,Q)問後の期待正答率の増分を最大化する。D>=2で時間 O(N log N+QNK+(QK)^D N)、領域 O(QNK+DN)
    template<class Queries, class Label>
    PlanResult select_for_accuracy_plan(const Queries& queries, Label&& label, Size turns,
                                       const Options& opt = no_limit) const {
        assert(turns > 0);
        const Size n = std::ranges::size(queries);
        turns = std::min(turns, n);
        if (turns <= 1 || k_ == 1 || count() == 1) {
            auto one = select_for_accuracy(queries, label, opt);
            return {one, one.best ? turns : 0};
        }
        // 仮説を条件に各観測が独立し、残りの候補がどの回答後も合法である場合に使う。
        Budget b(opt);
        PlanResult result;
        if (b.expired()) return expired_plan;
        auto [slot, g] = label_groups(label, b);
        if (b.expired()) return expired_plan;
        if (g == 1) return {Result{Choice{0, 0, 0}, n, false}, turns};
        const Size m = count();
        std::vector<double> label_mass(g), root(m);
        // 同じラベルの仮説を連続配置し、その中では元の順序で加算する。
        std::vector<Size> end(g);
        each(b, [&](Size i, Size, double w) {
            const Size z = slot[i];
            ++end[z];
            label_mass[z] += w;
        });
        Size pos = 0, leader = 0;
        b.loop(g, [&](Size z) {
            if (label_mass[z] > label_mass[leader]) leader = z;
            const Size length = end[z];
            end[z] = pos;
            pos += length;
        });
        each(b, [&](Size i, Size, double w) {
            // ラベル番号の配列を、並べ替え後の位置に書き換えて再利用する。
            const Size z = slot[i];
            slot[i] = end[z]++;
            root[slot[i]] = w;
        });

        std::vector<char> used(n);
        Size depth = 1;
        auto search = [&](auto evaluate, auto initial) {
            search_depths(b, n, turns, result, [&](Size q, Size d) {
                depth = d;
                return std::pair{evaluate(evaluate, q, d, initial), 0.0};
            });
        };

        // 事前の最多ラベル以外の質量が、この枝で達成できる利得の上限。
        auto improve = [&](auto& self, Size left, auto child, double gain, double upper) {
            for (Size j = 0; j != n && gain < upper; ++j) {
                if (used[j]) continue;
                gain = std::max(gain, self(self, j, left - 1, child));
                if (depth == n || b.stopped) break;
            }
            return gain;
        };

        // 二値では連続した2行を走査する。多値の確定回答では可能な仮説を回答別に絞る。
        if (std::integral<Prediction<QueryAt<Queries>>> && k_ > 2) {
            const auto answers = predictions<Size>(queries, b, 1, slot,
                [](Size, auto& row, Size i, Size y, double) { row[i] = y; });
            if (b.expired()) return expired_plan;
            // 位置変換を終えた配列を根の仮説列に転用し、同じ走査で各位置のラベルを記録する。
            std::vector<Size> labels(m);
            Size z = 0;
            b.loop(m, [&](Size i) {
                slot[i] = i;
                labels[i] = z;
                if (i + 1 == end[z]) ++z;
            });
            struct Group { std::vector<Size> indices; double upper = 0; };
            std::vector<std::vector<Group>> work(turns - 1);
            // 葉では回答ごとにラベルの質量を集計し、仮説の分割とコピーを省く。
            struct Mass { Size group; double sum, peak, reference; };
            std::vector<Mass> mass(k_);
            using Subset = std::span<const Size>;
            auto evaluate = [&](auto&& self, Size q, Size left, Subset subset) -> double {
                if (b.expired()) return 0;
                const auto& answer = answers[q];
                if (left == 1) {
                    b.template loop<256>(subset.size(), [&](Size j) {
                        const Size i = subset[j], group = labels[i];
                        auto& bin = mass[answer[i]];
                        bin.sum = (bin.group == group ? bin.sum : 0) + root[i];
                        bin.group = group;
                        if (group == leader) bin.reference = bin.sum;
                        bin.peak = std::max(bin.peak, bin.sum);
                    });
                    double gain = 0;
                    b.loop(k_, [&](Size y) {
                        gain += mass[y].peak - mass[y].reference;
                        mass[y] = {};
                    });
                    return gain;
                }
                // 同じ回答を出す仮説を次の節点に渡す。追加順がラベル順なので再整列は不要。
                auto& groups = work[left - 2];
                groups.resize(k_);
                b.template loop<256>(subset.size(), [&](Size j) {
                    const Size i = subset[j];
                    auto& group = groups[answer[i]];
                    group.indices.push_back(i);
                    if (labels[i] != leader) group.upper += root[i];
                });
                used[q] = 1;
                double total = 0;
                b.loop(k_, [&](Size y) {
                    auto& group = groups[y];
                    const Subset branch = group.indices;
                    if (branch.empty()) return;
                    // 両端のラベルが同じなら正答が確定。使用後に次の候補用に空ける。
                    total += labels[branch.front()] == labels[branch.back()] ? group.upper
                           : improve(self, left, branch, 0, group.upper);
                    group.indices.clear();
                    group.upper = 0;
                });
                used[q] = 0;
                return total;
            };
            search(evaluate, Subset(slot));
            return result;
        }
        const auto table = predictions<double>(queries, b, k_, slot,
            [m](Size, auto& row, Size i, Size y, double prob) { row[y * m + i] = prob; });

        if (b.expired()) return expired_plan;
        // 各枝は事前重みと尤度の積を持つ。正規化せずに葉の正答質量を合計できる。
        // 次段の重みは読む前に全件を書き込む。深さごとに連続する m 要素を使う。
        auto work = std::make_unique_for_overwrite<double[]>((turns - 1) * m);
        auto evaluate = [&](auto&& self, Size q, Size left, const double* w) -> double {
            if (b.expired()) return 0;
            used[q] = 1;
            double* next = left > 1 ? work.get() + (left - 2) * m : nullptr;
            // 葉ではスコアだけを計算し、内部節点では次の探索用の重みと上限も作る。
            double total = 0;
            b.loop(k_, [&](Size y) {
                const double* row = table[q].data() + y * m;
                Size z = 0;
                double sum = 0, peak = 0, reference = 0, upper = 0;
                b.template loop<256>(m, [&](Size i) {
                    const double p = w[i] * row[i];
                    if (next) next[i] = p;
                    sum += p;
                    if (i + 1 == end[z]) {
                        peak = std::max(peak, sum);
                        if (z == leader) reference = sum;
                        else if (next) upper += sum;
                        ++z;
                        sum = 0;
                    }
                });
                total += next ? improve(self, left, next, peak - reference, upper) : peak - reference;
            });
            used[q] = 0;
            return total;
        };
        search(evaluate, root.data());
        return result;
    }

    // 値は有効仮説ごとに1回取得する。予測の呼び出し順に依存しないモデルを使う。
    // 実数値の期待二乗誤差の減少を最大化する。確定 O(Q(N+K))、密な予測 O(QNK)
    template<class Queries, class Value>
    Result select_for_squared_error(const Queries& queries, Value&& value, const Options& opt = no_limit) const {
        return run(queries, opt, [&](const Budget& b, auto scan) {
            auto x = target_values(value, b);
            if (!x.varies) { scan(zero); return; }
            const Size pivot = x.pivot;
            const double max_weight = weights_[hypothesis(pivot)];

            // 各値を読み取った位置に重み付き偏差を書き戻す。
            using P = Prediction<QueryAt<Queries>>;
            auto mass = answer_bins<P>(k_), covariance = answer_bins<P>(k_);
            auto first = answer_bins<P>(std::integral<P> ? 0 : k_);
            each(b, [&](Size i, Size, double w) { x.values[i] = w * x.centered(i); });
            scan([&](const auto& q) {
                if constexpr (std::integral<P>) {
                    b.loop(k_, [&](Size y) { mass[y] = covariance[y] = 0; });
                } else {
                    // 最も重い仮説の予測を基準にする。全てが同じ分布なら共分散は厳密に0。
                    Size h = hypothesis(pivot);
                    outcomes(model_(h, q), b, [&](Size y, double prob) {
                        first[y] = prob;
                        covariance[y] = 0;
                        mass[y] = max_weight * prob;
                    });
                }
                each(b, [&](Size i, Size h, double w) {
                    if constexpr (!std::integral<P>) {
                        if (i == pivot) return;
                    }
                    outcomes(model_(h, q), b, [&](Size y, double prob) {
                        mass[y] += w * prob;
                        if constexpr (std::integral<P>) covariance[y] += x.values[i];
                        else if (!std::floating_point<P> || y == 1)
                            covariance[y] += x.values[i] * (prob - first[y]);
                    });
                });
                // 二値の共分散は符号だけが異なる。1-p の丸めによる差分の消失も避ける。
                if constexpr (std::floating_point<P>) covariance[0] = -covariance[1];
                // 利得は回答別の共分散の二乗を回答質量で割った和。
                // 共分散の総和は0なので、最多回答には残りの回答の和の逆符号を使う。
                Size anchor = 0;
                double gain = 0, rest = 0;
                b.loop(mass.size() - 1, [&](Size i) {
                    Size y = i + 1;
                    if (mass[y] > mass[anchor]) std::swap(y, anchor);
                    if (mass[y] == 0) return;
                    const double c = covariance[y];
                    gain += c / mass[y] * c;
                    rest += c;
                });
                if (!b.stopped) gain += rest / mass[anchor] * rest;
                return gain;
            });
        });
    }

    // 最小期待損失の改善量から質問費用を引いて最大化する O(NA+QNKA)
    template<class Queries, class Actions, class Loss, class Cost>
    Result select_for_decision(const Queries& queries, const Actions& actions, Loss&& loss,
                               Cost&& cost, const Options& opt = no_limit) const
        requires std::invocable<Cost&, const QueryAt<Queries>&> {
        assert(std::ranges::size(queries) == 0 || std::ranges::size(actions) > 0);
        return run(queries, opt, [&](const Budget& b, auto scan) {
            const Size a = std::ranges::size(actions);
            assert(a <= std::vector<double>().max_size() / k_);
            if (a == 1) { scan(zero); return; }
            // 1 MiBまでの行は保持する。上限を超えた分だけ一時行を使う。
            const Size saved = std::min(count(), Size(131072) / std::max(a, Size{1}));
            std::vector<double> cache((saved + (saved < count())) * a), mean(a);
            auto row_at = [&](Size i) { return cache.data() + std::min(i, saved) * a; };
            auto read_row = [&](Size h, double* row) {
                double lo = std::numeric_limits<double>::infinity();
                b.loop(a, [&](Size j) {
                    row[j] = static_cast<double>(loss(actions[j], h));
                    assert(std::isfinite(row[j]));
                    lo = std::min(lo, row[j]);
                });
                return lo;
            };

            // 仮説ごとの最小損失を共通項として引き、平均の桁落ちを減らす。
            each(b, [&](Size i, Size h, double w) {
                double* row = row_at(i);
                const double origin = read_row(h, row);
                b.loop(a, [&](Size j) { mean[j] += w * (row[j] - origin); });
            });
            Size best = 0;
            b.loop(a, [&](Size j) { if (mean[j] < mean[best]) best = j; });

            // 全計算で共通の基準行動を使う。再計算する行も同じ処理で損失差に変換する。
            auto make_delta = [&](double* row, double w) {
                const double ref = row[best];
                b.loop(a, [&](Size j) { row[j] = w * (ref - row[j]); });
            };
            b.loop(saved, [&](Size i) {
                const Size h = hypothesis(i);
                make_delta(cache.data() + i * a, weights_[h]);
            });

            // 全行がそろうときだけ、どの仮説でも改善しない行動を省ける。
            const Size columns = saved == count() ? useful_columns(cache, a, best, b) : a;
            if (columns == 0) { scan(zero); return; }
            // 一つの損失差だけが残った場合は、回答別の正負の総量から利得を求める。
            using P = Prediction<QueryAt<Queries>>;
            if (columns == 1) {
                auto table = answer_bins<P>(k_);
                scan([&](const auto& q) {
                    each(b, [&](Size i, Size h, double) {
                        const double d = cache[i * a];
                        outcomes(model_(h, q), b, [&](Size y, double p) { table[y] += p * d; });
                    });
                    double pos = 0, neg = 0;
                    b.loop(table.size(), [&](Size y) {
                        const double v = std::exchange(table[y], 0.0);
                        pos += std::max(v, 0.0);
                        neg += std::max(-v, 0.0);
                    });
                    return std::min(pos, neg);
                });
                return;
            }
            constexpr Size width = 4;
            const Size blocks = std::integral<P> ? 0 : saved / width;
            const Size first_single = blocks * width;
            std::vector<std::array<double, width>> panel(blocks ? k_ : 0);
            std::vector<double> table(k_ * columns);
            scan([&](const auto& q) {
                // 確率モデルでは、キャッシュにある複数仮説の寄与をまとめて損失表に加える。
                if constexpr (!std::integral<P>) {
                    b.template loop<32 / width>(blocks, [&](Size block) {
                        const Size first = block * width;
                        const double* diff = cache.data() + first * a;
                        for (Size t = 0; t < width; ++t) {
                            Size h = hypothesis(first + t);
                            outcomes(model_(h, q), b, [&](Size y, double p) { panel[y][t] = p; });
                        }
                        b.loop(k_, [&](Size y) {
                            double* row = table.data() + y * columns;
                            const auto& prob = panel[y];
                            b.loop(columns, [&](Size j) {
                                double v = row[j];
                                for (Size t = 0; t < width; ++t) v += prob[t] * diff[t * a + j];
                                row[j] = v;
                            });
                        });
                    });
                }
                // 確定回答、端数、キャッシュ上限を超えた仮説は1行ずつ扱う。
                b.loop(count() - first_single, [&](Size offset) {
                    const Size i = first_single + offset;
                    Size h = hypothesis(i);
                    double* diff = row_at(i);
                    if (i >= saved) {
                        read_row(h, diff);
                        make_delta(diff, weights_[h]);
                    }
                    outcomes(model_(h, q), b, [&](Size y, double p) {
                        double* row = table.data() + y * columns;
                        b.loop(columns, [&](Size j) { row[j] += p * diff[j]; });
                    });
                });
                // 基準行動が丸めで僅かに最良を外れても、事前に得られる改善まで質問の手柄にしない。
                b.loop(columns, [&](Size j) { mean[j] = 0; });
                double gain = 0;
                b.loop(k_, [&](Size y) {
                    double v = 0;
                    b.loop(columns, [&](Size j) {
                        const double d = std::exchange(table[y * columns + j], 0.0);
                        mean[j] += d;
                        v = std::max(v, d);
                    });
                    gain += v;
                });
                double before = 0;
                b.loop(columns, [&](Size j) { before = std::max(before, mean[j]); });
                return gain - before;
            });
        }, cost);
    }

    // 費用を0として期待損失の改善を最大化する O(NA+QNKA)
    template<class Queries, class Actions, class Loss>
    Result select_for_decision(const Queries& queries, const Actions& actions, Loss&& loss,
                               const Options& opt = no_limit) const {
        return select_for_decision(queries, actions, loss, zero, opt);
    }

    // 以下の先読みは最初に聞く1問を返す。実回答を observe し、その位置を除いて再計画する。
    // 整数ラベルの D 問後の期待情報利得を最大化する O(N log N + (QK)^D N)
    template<class Queries, class Label>
    PlanResult select_for_target_plan(const Queries& queries, Label&& label, Size turns,
                                      const Options& opt = no_limit) const {
        return plan<true>(queries, turns, opt, [&] { return select_for_target(queries, label, opt); },
            [&](const Budget& b, const auto& weights, bool& constant, bool& unique) {
                auto [slot, g] = label_groups(label, b);
                constant = g == 1;
                // 各ラベルが一意なら仮説全体の計算をそのまま使う。
                unique = g == count();
                const Size groups = constant || unique ? 0 : g;
                std::vector<double> prior(groups);
                if (groups) b.loop(count(), [&](Size i) { prior[slot[i]] += weights[i]; });
                // 回答列ごとにラベルの分布が事前分布からどれだけ変化したかをビットで測る。
                return [&, slot = std::move(slot), mass = std::vector<double>(groups), prior = std::move(prior)]
                       (Size size, auto at) mutable {
                    double p = 0;
                    b.template loop<256>(size, [&](Size j) {
                        const auto [i, w] = at(j);
                        mass[slot[i]] += w;
                        p += w;
                    });
                    double gain = 0;
                    b.loop(mass.size(), [&](Size z) {
                        const double w = std::exchange(mass[z], 0.0);
                        if (w > 0) gain += w * std::log2((w / p) / prior[z]);
                    });
                    return gain;
                };
            });
    }

    // 仮説全体の D 問後の期待情報利得を最大化する O((QK)^D N)
    template<class Queries>
    PlanResult select_plan(const Queries& queries, Size turns, const Options& opt = no_limit) const {
        return plan<true>(queries, turns, opt, [&] { return select(queries, opt); },
            [](const Budget&, const auto&, bool&, bool&) { return zero; });
    }

    // 1問の情報利得で F=max(finalists,D) 問に絞る。approximate() が偽でも候補外の組合せは未探索
    // 共通標本 S 個を使う。絞り込み時 O(N+QSK+Q log Q+(FK)^D N)、省略時 O((QK)^D N)
    template<class Queries, std::uniform_random_bit_generator Rng>
    ScreenedPlanResult select_screened_plan(const Queries& queries, Size samples, Size finalists,
                                            Size turns, Rng& rng, const Options& opt = no_limit) const {
        assert(samples > 0 && finalists > 0 && turns > 0);
        if (turns == 1) {
            const auto r = select_screened(queries, samples, finalists, rng, opt);
            return {{r, Size(r.best.has_value())}, r.screened};
        }
        finalists = std::max(finalists, turns);
        if (k_ == 1 || count() == 1 || finalists >= std::ranges::size(queries))
            return {select_plan(queries, turns, opt), 0};

        const Budget b(opt);
        ScreenedResult r;
        auto top = shortlist(queries, samples, finalists, rng, b, r, true);
        if (!b.expired()) {
            // 質問本体を複製せず、添字だけを変換する。
            const auto subset = top | std::views::transform([&](const auto& key) -> decltype(auto) {
                return queries[key.second];
            });
            auto result = select_plan(subset, turns, {.deadline = b.end});
            // 全仮説ですでに1問目を全件比較済みなら、同じ深さの部分結果で上書きしない。
            if (result.best && (result.turns > 1 || samples < count())) {
                result.best->index = top[result.best->index].second;
                return {result, r.screened};
            }
        }
        // 精査が終わらなければ1問の値を返す。標本数が十分ならこの値も全仮説で計算済み。
        if (samples >= count()) r.evaluated = r.screened;
        r.timed_out = true;
        return {{r, Size(r.best.has_value())}, r.screened};
    }

    // D 問後の期待二乗誤差の減少を最大化する O((QK)^D N)
    template<class Queries, class Value>
    PlanResult select_for_squared_error_plan(const Queries& queries, Value&& value, Size turns,
                                             const Options& opt = no_limit) const {
        return plan(queries, turns, opt, [&] { return select_for_squared_error(queries, value, opt); },
            [&](const Budget& b, const auto& prior, bool& constant, bool&) {
                auto x = target_values(value, b);
                constant = !x.varies;
                if (!constant) b.loop(x.values.size(), [&](Size i) { x.values[i] = prior[i] * x.centered(i); });
                return [&, pivot = x.pivot, delta = std::move(x.values)](Size size, auto at) {
                    // 重み付き偏差の総和は0。全仮説が残る枝では共通の確率を引いて桁落ちを避ける。
                    const double base = size == delta.size() ? at(pivot).second : 0;
                    double p = 0, sum = 0;
                    b.template loop<256>(size, [&](Size j) {
                        const auto [i, prob] = at(j);
                        p += prior[i] * prob;
                        sum += (prob - base) * delta[i];
                    });
                    return p > 0 ? sum / p * sum : 0;
                };
            });
    }

    // 指定問数を使い切る。score は最小期待損失の改善量 gain から全質問の期待費用を引いた値
    // 回答に応じた後続質問も含めて期待純利得を最大化する O((QK)^D NA)
    template<class Queries, class Actions, class Loss, class Cost>
    PlanResult select_for_decision_plan(const Queries& queries, const Actions& actions, Loss&& loss,
                                        Size turns, Cost&& cost, const Options& opt = no_limit) const
        requires std::invocable<Cost&, const QueryAt<Queries>&> {
        const Size a = std::ranges::size(actions);
        assert(std::ranges::size(queries) == 0 || a > 0);
        return plan(queries, turns, opt, [&] { return select_for_decision(queries, actions, loss, cost, opt); },
            [&](const Budget& b, const auto& prior, bool& constant, bool&) {
                assert(a <= std::vector<double>().max_size() / count());
                std::vector<double> delta(count() * a);
                const auto initial = best_action(actions, loss, b, [&](Size i, Size j, double v) {
                    delta[i * a + j] = v;
                });
                // 質問前の最良行動を基準として、各仮説で行動を変更する利得を保存する。
                b.loop(count(), [&](Size i) {
                    auto* row = delta.data() + i * a;
                    const auto base = row[initial.index];
                    b.loop(a, [&](Size j) { row[j] = prior[i] * (base - row[j]); });
                });
                const Size columns = useful_columns(delta, a, initial.index, b);
                constant = columns == 0;
                // 同じ仮説の回答確率を隣り合う行動で使い回す。最大4行動を同時に集計する。
                return [&, columns, delta = std::move(delta)](Size size, auto at) {
                    double best = 0;
                    auto evaluate = [&](Size j, auto gains) {
                        b.template loop<256>(size, [&](Size i) {
                            const auto [h, prob] = at(i);
                            for (Size k = 0; k < gains.size(); ++k)
                                gains[k] += prob * delta[h * a + j + k];
                        });
                        best = std::max(best, std::ranges::max(gains));
                    };
                    b.loop(columns / 4, [&](Size j) { evaluate(4 * j, std::array<double, 4>{}); });
                    // 確率モデルでは端数も2行動で積を共有する。確定回答は積が不要なので1行動ずつ足す。
                    const Size tail = columns - columns % 4;
                    if constexpr (std::integral<Prediction<QueryAt<Queries>>>) {
                        for (Size j = tail; j < columns; ++j) evaluate(j, std::array<double, 1>{});
                    } else {
                        if (columns % 4 >= 2) evaluate(tail, std::array<double, 2>{});
                        if (columns % 2) evaluate(columns - 1, std::array<double, 1>{});
                    }
                    return best;
                };
            }, cost, a == 1);
    }

    // 費用を0として D 問後の最小期待損失の改善量を最大化する O((QK)^D NA)
    template<class Queries, class Actions, class Loss>
    PlanResult select_for_decision_plan(const Queries& queries, const Actions& actions, Loss&& loss,
                                        Size turns, const Options& opt = no_limit) const {
        return select_for_decision_plan(queries, actions, loss, turns, zero, opt);
    }

    // 実回答の自然対数尤度（不可能は負の無限大）で更新し、全て不可能なら元に戻す O(N)
    template<class LogLike>
    bool observe_log_likelihood(LogLike&& log_like) {
        // 全て不可能なら重みを変更しない。表示で0に丸まっただけの仮説は残す。
        const Size n = weights_.size();
        pending_.resize(n);
        double peak_like = neg_inf, min_like = std::numeric_limits<double>::infinity();
        // 表示から消えた有限重みがなければ、以前に不可能と確定した仮説を全走査から省く。
        const bool sparse = !hidden_ && !active_.empty();
        auto possible = [&](auto f) {
            if (sparse) { for (Size h : active_) f(h); }
            else { for (Size h = 0; h < n; ++h) f(h); }
        };
        possible([&](Size h) {
            if (logs_[h] == neg_inf) { pending_[h] = neg_inf; return; }
            const double ll = static_cast<double>(log_like(h));
            assert(std::isfinite(ll) || ll == neg_inf);
            pending_[h] = ll;
            peak_like = std::max(peak_like, ll);
            min_like = std::min(min_like, ll);
        });
        if (peak_like == neg_inf) return false;
        if (peak_like == min_like) return true;

        // 対数重みの最大値を0に移す。表示で0に丸まっても有限な対数重みは残す。
        double peak = neg_inf;
        possible([&](Size h) {
            logs_[h] += pending_[h] - peak_like;
            peak = std::max(peak, logs_[h]);
        });
        double sum = 0;
        possible([&](Size h) {
            logs_[h] -= peak;
            weights_[h] = std::exp(logs_[h]);
            sum += weights_[h];
        });
        normalize(sum, sparse);
        return true;
    }

    // 実際に質問した q の回答 y を反映する。確定 O(N)、確率列の生成込みで最大 O(NK)
    template<class Query>
    bool observe(const Query& q, Size y) {
        assert(y < k_);
        // 両方の呼出し演算子があるときは選択と同じ const 版を使う。
        using Observer = std::conditional_t<std::invocable<const Model&, Size&, const Query&>,
                                            const Model, Model>;
        return observe_log_likelihood([&](Size h) {
            decltype(auto) pred = static_cast<Observer&>(model_)(h, q);
            using P = std::remove_cvref_t<decltype(pred)>;
            if constexpr (std::integral<P>) {
                assert(static_cast<Size>(pred) < k_);
                return static_cast<Size>(pred) == y ? 0.0 : neg_inf;
            } else if constexpr (std::floating_point<P>) {
                // 回答0では、小さい回答1の確率も log1p で保持する。
                const double p = binary_probability(static_cast<double>(pred));
                return y == 1 ? std::log(p) : std::log1p(-p);
            } else {
#ifndef NDEBUG
                outcomes(pred, Budget(no_limit), [](Size, double) {});
#endif
                return std::log(static_cast<double>(pred[y]));
            }
        });
    }
};

#if __INCLUDE_LEVEL__ == 0
#include <source_location>
namespace active_query_test {
using Size = std::size_t;
using Real = long double;  // 照合する参照値の計算専用
using Row = std::vector<double>;
using Matrix = std::vector<Row>;
using Tensor = std::vector<Matrix>;
using Dist = std::vector<Real>;

void check(bool ok, std::source_location where = std::source_location::current()) {
    if (!ok) {
        std::cerr << where.file_name() << ':' << where.line() << '\n';
        std::abort();
    }
}
void near(Real a, Real b, Real eps = 2e-11L, std::source_location where = std::source_location::current()) {
    if (!(std::abs(a - b) <= eps * (1 + std::abs(b)))) {
        std::cerr << where.line() << ": " << std::setprecision(19) << a << " != " << b << '\n';
        std::abort();
    }
}
Real entropy(const Dist& p) {
    Real v = 0;
    for (Real x : p) if (x > 0) v -= x * std::log2(x);
    return v;
}
Dist normalized(Dist p) {
    const Real total = std::accumulate(p.begin(), p.end(), 0.0L);
    for (auto& x : p) x /= total;
    return p;
}

// 事後分布を回答ごとに実体化し、質問前後の損失を直接評価する独立参照。
template<class Risk>
Real reference(const Dist& prior, const Matrix& pred, Risk risk) {
    Real result = risk(prior);
    Dist post(prior.size());
    for (Size y = 0; y < pred.front().size(); ++y) {
        for (Size h = 0; h < prior.size(); ++h) post[h] = prior[h] * pred[h][y];
        const Real mass = std::accumulate(post.begin(), post.end(), 0.0L);
        if (mass > 0) {
            for (Real& v : post) v /= mass;
            result -= mass * risk(post);
        }
    }
    return result;
}

void random_models() {
    std::mt19937 rng(27491);
    for (int trial = 0; trial < 420; ++trial) {
        const Size n = 1 + rng() % 13, k = 1 + rng() % 6, nq = 1 + rng() % 7;
        const Size ng = 1 + rng() % n, na = 1 + rng() % 6;
        Row raw(n);
        std::vector<Size> group(n);
        for (Size h = 0; h < n; ++h) {
            raw[h] = static_cast<double>(rng() % 17);
            group[h] = rng() % ng;
        }
        raw[0] += 1;
        Tensor table(nq, Matrix(n, Row(k)));
        for (auto& mat : table) for (auto& row : mat) {
            for (auto& x : row) x = static_cast<double>(rng() % 11);
            row[rng() % k] += 1;
            const double sum = std::accumulate(row.begin(), row.end(), 0.0);
            for (auto& x : row) x /= sum;
        }
        Matrix loss(na, Row(n));
        for (auto& row : loss)
            for (auto& x : row) x = static_cast<double>(rng() % 73) - 35;
        auto model = [&](Size h, Size q) -> const Row& { return table[q][h]; };
        auto id = [&](Size h) { return -17LL - 130003LL * static_cast<long long>(group[h]); };
        auto actions = std::views::iota(Size{0}, na);
        auto action_loss = [&](Size a, Size h) { return loss[a][h]; };
        auto cost = [&](Size q) { return static_cast<double>(q) * 0.021 + 0.2; };
        ActiveQuerySelector s(raw, k, model);
        Dist prior = normalized(Dist(raw.begin(), raw.end()));

        auto grouped = [&](const Dist& p) {
            Dist g(ng);
            for (Size h = 0; h < n; ++h) g[group[h]] += p[h];
            return g;
        };
        auto target = [&](const Dist& p) { return entropy(grouped(p)); };
        auto accuracy = [&](const Dist& p) { return 1 - std::ranges::max(grouped(p)); };
        auto decision = [&](const Dist& p) {
            Real best = std::numeric_limits<Real>::infinity();
            for (const auto& row : loss)
                best = std::min(best, std::inner_product(p.begin(), p.end(), row.begin(), 0.0L));
            return best;
        };

        // 質問順の変更、推薦と異なる質問の観測、外部重みでの再開を混ぜる。
        for (int step = 0; step < 6; ++step) {
            std::vector<Size> queries(nq);
            std::iota(queries.begin(), queries.end(), 0);
            std::shuffle(queries.begin(), queries.end(), rng);
            // 全候補の値に加えて、まとめて選んだ位置も各目的の参照値で確認する。
            std::array<Dist, 5> scores;
            auto value = [&](Size h) { return loss[0][h]; };
            auto variance = [&](const Dist& p) {
                Real mean = 0, var = 0;
                for (Size h = 0; h < n; ++h) mean += p[h] * value(h);
                for (Size h = 0; h < n; ++h) var += p[h] * (value(h)-mean) * (value(h)-mean);
                return var;
            };
            for (Size q : queries) {
                const std::array one{q};
                const auto& pred = table[q];
                scores[0].push_back(reference(prior, pred, entropy));
                scores[1].push_back(reference(prior, pred, target));
                scores[2].push_back(reference(prior, pred, accuracy));
                scores[3].push_back(reference(prior, pred, variance));
                const Real improvement = reference(prior, pred, decision);
                scores[4].push_back(improvement - cost(q));

                near(s.select(one).best->gain, scores[0].back());
                near(s.select_for_target(one, id).best->gain, scores[1].back());
                near(s.select_for_accuracy(one, id).best->gain, scores[2].back());
                near(s.select_for_squared_error(one, value).best->gain, scores[3].back());
                const auto d = s.select_for_decision(one, actions, action_loss, cost);
                near(d.best->gain, improvement);
                near(d.best->score, scores[4].back());
            }
            const std::array results{s.select(queries), s.select_for_target(queries, id),
                s.select_for_accuracy(queries, id), s.select_for_squared_error(queries, value),
                s.select_for_decision(queries, actions, action_loss, cost)};
            for (Size m = 0; m < results.size(); ++m) {
                const auto& r = results[m];
                check(r.best && !r.timed_out && r.evaluated == nq && r.best->index < nq);
                const Real optimum = std::ranges::max(scores[m]);
                near(r.best->score, optimum);
                near(scores[m][r.best->index], optimum);
            }
            for (Size h = 0; h < n; ++h) near(s.weights()[h],prior[h]);
            const Size actual = rng() % nq, y = rng() % k;
            Dist next(prior);
            for (Size h = 0; h < n; ++h) next[h] *= table[actual][h][y];
            const bool supported = std::ranges::max(next) > 0;
            check(s.observe(actual,y) == supported);
            if (supported) prior = normalized(next);
            if (step == 2) {
                std::shuffle(raw.begin(), raw.end(), rng);
                s.reset(raw);
                prior = normalized(Dist(raw.begin(), raw.end()));
            }
        }
    }
}

void examples() {
    using std::array;
    // 4仮説のうち、特定したいのは提出先だけ。無関係な箱の色も予測できる。
    auto p = [](Size h, int q) {
        if (q == 10) return static_cast<double>(h % 2);
        if (q == 11) return h / 2 == 1 ? 0.9 : 0.1;
        return 0.5;
    };
    auto label = [](Size h) { return h / 2; };
    auto qs = std::views::iota(10, 13);
    ActiveQuerySelector s(4, 2, p);
    check(s.select(qs).best->index == 0);
    check(s.select_for_target(qs,label).best->index == 1);
    auto acc = s.select_for_accuracy(qs,label);
    check(acc.best->index == 1);
    near(acc.best->gain,0.4L);
    auto loss = [&](Size a, Size h) { return a == label(h) ? 1e15 : 1e15 + 1; };
    auto acts = std::views::iota(0u,2u);
    near(s.select_for_decision(qs,acts,loss).best->gain,0.4L);
    auto too_costly = s.select_for_decision(qs,acts,loss,[](int q){return q == 11 ? 1.0 : 0.1;});
    check(too_costly.best->index == 0);
    near(too_costly.best->score,-0.1L);
    check(s.select(array{10,10,10}).best->index == 0);
    check(s.select_for_accuracy(array{11,11},label).best->index == 0);
    near(s.select_for_target(qs,[](Size){return -1;}).best->gain,0);
    near(s.select_for_target(qs,[](Size h){return h;}).best->gain,s.select(qs).best->gain);

    // bool、スカラー、2要素配列の契約、重みの所有と部分ビューからのreset。
    auto arr = [&](Size h, int q) { const double v = p(h,q); return array{1-v,v}; };
    ActiveQuerySelector pair(4,2,arr);
    for (int q : qs) for (Size y : {0u,1u}) {
        s.reset(array{2.0,0.0,5.0,1.0});
        pair.reset(array{20.0,0.0,50.0,10.0});
        near(s.select(qs).best->gain,pair.select(qs).best->gain);
        check(s.observe(q,y) == pair.observe(q,y));
        for (Size h = 0; h < 4; ++h) near(s.weights()[h],pair.weights()[h]);
    }
    Row raw{1,3,5};
    s.reset(raw);
    raw.clear();
    s.reset(s.weights().subspan(1));
    near(s.weights()[0],3.0L/8);
    auto exact = [](Size h, int q) { return h == static_cast<Size>(q); };
    ActiveQuerySelector d(8,2,exact);
    check(d.observe(5,1));
    check(!d.observe(5,0));
    near(d.weights()[5],1);
    d.reset(array{1.0,3.0});
    near(d.select(array{0,1}).best->gain,entropy(Dist{0.25L,0.75L}));

    // 表示上0になった仮説が復帰する。全て不可能な観測は状態を変えない。
    ActiveQuerySelector tiny(array{0.0,2.0,3.0},2,exact);
    constexpr double inf = std::numeric_limits<double>::infinity();
    check(tiny.observe_log_likelihood([](Size h){return h == 1 ? -4000.0 : 0.0;}));
    check(tiny.weights()[1] == 0);
    check(!tiny.observe_log_likelihood([&](Size){return -inf;}));
    check(tiny.observe_log_likelihood([](Size h){return h == 1 ? 4000.0 : 0.0;}));
    near(tiny.weights()[1],0.4L);
    check(tiny.observe_log_likelihood([](Size){return 1e300;}));
    near(tiny.weights()[1],0.4L);
    // 両端を含む測定則を、生の回答と区分化した選択で共有する。
    constexpr array probs{array{0.50,0.10,0.34,0.06}, array{0.10,0.30,0.04,0.56}};
    auto lm = [&](Size h,int lo,int hi) {
        const auto& v = probs[h];
        return std::log(std::accumulate(v.begin()+lo,v.begin()+hi+1,0.0));
    };
    auto bands = [&](Size h,int) {
        return active_query::integer_bands(array{0,2,4},[&](int lo,int hi){return lm(h,lo,hi);});
    };
    near(active_query::integer_bands(array{0,1,4},[&](int lo,int hi){return lm(0,lo,hi);})[0],0.5);
    ActiveQuerySelector coarse(2,2,bands);
    near(coarse.select_for_accuracy(array{0},[](Size h){return h;}).best->gain,0.1);
    check(coarse.observe_log_likelihood([&](Size h){return lm(h,2,2);}));
    near(coarse.weights()[0],0.34L/0.38L);
}

// 標本による粗評価を単純な全ソートで再現し、両段階の候補と値を照合する。
void selection_stages() {
    constexpr Size n = 43, nq = 27, samples = 9, finalists = 5;
    std::mt19937 gen(9881);
    Row w(n);
    Matrix p(nq, Row(n));
    for (auto& v : w) v = static_cast<double>(gen() % 101);
    for (auto& row : p) for (auto& v : row) v = static_cast<double>(gen() % 997)/997;
    w.front() = 300;
    w[10] = 1200;
    w[11] = 0;
    auto model = [&](Size h, Size q) { return p[q][h]; };
    auto qs = std::views::iota(Size{0},nq);
    ActiveQuerySelector s(w,2,model);
    // 非標準のURBGでも同じ公開契約で使える。
    struct Rng {
        using result_type = std::uint32_t;
        std::uint32_t x;
        static constexpr result_type min() { return 0; }
        static constexpr result_type max() { return UINT32_MAX; }
        result_type operator()() { x = x * 1664525u + 1013904223u; return x; }
    };
    // 累積和を毎回先頭から調べる独立な参照実装で、標本・候補の両段階を再現する。
    for (Size keep : {Size{3}, Size{8}}) {
        for (unsigned seed = 0; seed < 100; ++seed) {
            Rng a{seed}, b{seed};
            auto r = s.select_screened(qs, samples, keep, a);
            check(!r.approximate() && !r.timed_out && r.screened == nq && r.evaluated == keep);
            std::vector<Size> pool(nq);
            std::iota(pool.begin(), pool.end(), Size{0});
            auto rank_sample = [&](Size m, Size limit) {
                std::vector<Size> indices, tail;
                Row weights, cumulative;
                double total = 0;
                for (Size h = 0; h < n; ++h) {
                    const double v = s.weights()[h];
                    if (v > 1.0 / static_cast<double>(m)) {
                        indices.push_back(h);
                        weights.push_back(v);
                    } else if (v > 0) {
                        tail.push_back(h);
                        cumulative.push_back(total += v);
                    }
                }
                const Size slots = m - weights.size();
                for (Size j = 0; j < slots; ++j) {
                    const double u = std::generate_canonical<double, 53>(b);
                    const double cut = (static_cast<double>(j) + u) * (total / static_cast<double>(slots));
                    auto it = std::upper_bound(cumulative.begin(), cumulative.end(), cut);
                    indices.push_back(tail[std::min(tail.size()-1, static_cast<Size>(it-cumulative.begin()))]);
                    weights.push_back(total / static_cast<double>(slots));
                }
                std::vector<std::pair<double, Size>> order;
                const Dist prior(weights.begin(), weights.end());
                for (Size q : pool) {
                    Matrix pred;
                    for (Size h : indices) pred.push_back({1-model(h,q),model(h,q)});
                    order.emplace_back(-static_cast<double>(reference(prior,pred,entropy)),q);
                }
                std::sort(order.begin(),order.end());
                pool.resize(limit);
                for (Size j = 0; j < limit; ++j) pool[j] = order[j].second;
            };
            if (nq / 4 > keep) {
                rank_sample(samples / 2, nq / 4);
                rank_sample(2 * samples, keep);
            } else rank_sample(samples, keep);
            check(a.x == b.x);
            const auto exact = s.select(pool);
            check(r.best->index == pool[exact.best->index]);
            near(r.best->gain,exact.best->gain);
        }
    }
    // 一つの仮説が事前分布のほぼ全質量を占めても、残りの標本枠は尾部から取る。
    // 全候補に同じ重い仮説を二重に評価せず、途中で消えた仮説も呼ばない。
    {
        Row skewed(64, 1e-90);
        skewed[0] = 1;
        skewed[1] = 0;
        std::vector<Size> visits(skewed.size());
        auto bit = [&](Size h, Size) {
            ++visits[h];
            return h % 2;
        };
        ActiveQuerySelector selector(skewed, 2, bit);
        const auto r = selector.select_screened(qs, 9, 3, gen);
        check(!r.approximate() && r.screened == nq && r.evaluated == 3 && r.best->index == 0);
        check(visits[0] == nq + nq / 4 + 3 && visits[1] == 0);
        check(std::accumulate(visits.begin(), visits.end(), Size{0}) ==
              nq * 4 + (nq / 4) * 18 + 3 * (skewed.size() - 1));
    }
    auto full = s.select_screened(qs,n,1,gen);
    check(full.evaluated == nq && full.screened == 0 && full.best->index == s.select(qs).best->index);
    check(!s.select_screened(qs,4,1,gen,{.time_limit_us=0}).best);
    check(!s.select_screened(std::array<Size,0>{},4,1,gen,{.time_limit_us=0}).timed_out);

    // コールバック回数で遅延箇所を指定し、粗評価の途中・精査の途中を区別する。
    using Clock = std::chrono::steady_clock;
    constexpr Size first = samples / 2, middle = nq * first;
    constexpr Size refined = middle + (nq / 4) * (2 * samples);
    for (Size slow_at : {Size{0}, 2 * first, middle, middle + 2 * samples, refined, refined + n - 1}) {
        const auto deadline = Clock::now()+std::chrono::milliseconds(30);
        Size calls = 0;
        ActiveQuerySelector delayed(w,2,[&](Size h,Size q){
            if (calls++ == slow_at) std::this_thread::sleep_until(deadline);
            return model(h,q);
        });
        auto r = delayed.select_screened(qs,samples,finalists,gen,{.deadline=deadline});
        check(r.timed_out);
        check(r.screened == std::min(nq,slow_at/first));
        check(r.evaluated == (slow_at > refined ? 1u : 0u));
        check(r.approximate() == (slow_at > 0 && slow_at <= refined));
        check(r.best.has_value() == (slow_at > 0));
    }
}

// 葉ごとに未正規化の正答質量を足す参照実装。到達可能な全ての質問順と回答を列挙する。
void finite_horizon() {
    std::mt19937 gen(82411);
    for (int trial = 0; trial < 100; ++trial) {
        const Size n = 3 + gen() % 7, k = 2 + gen() % 2, nq = 2 + gen() % 4;
        Row w(n);
        std::vector<int> group(n);
        for (Size h = 0; h < n; ++h) {
            w[h] = static_cast<double>(1 + gen() % 6);
            group[h] = static_cast<int>(gen() % 3);
        }
        w[0] = 0;
        Tensor table(nq, Matrix(n, Row(k)));
        for (auto& question : table) {
            for (auto& row : question) {
                for (double& v : row) v = static_cast<double>(1 + gen() % 6);
                const double sum = std::accumulate(row.begin(),row.end(),0.0);
                for (double& v : row) v /= sum;
                if (trial % 2 == 0) {
                    std::fill(row.begin(),row.end(),0);
                    row[gen() % k] = 1;
                }
            }
        }
        auto label = [&](Size h) { return 10000000000LL * group[h] - 5; };
        std::vector<Size> qs(nq);
        std::iota(qs.begin(),qs.end(),Size{0});
        Size calls = 0;
        ActiveQuerySelector solver(w,k,[&](Size h, Size q) -> const Row& {
            ++calls;
            return table[q][h];
        });
        const auto before = solver.weights();
        Dist initial(before.begin(),before.end());
        auto accuracy = [&](const Dist& weights) {
            std::array<Real,3> mass{};
            for (Size h = 0; h < n; ++h) mass[static_cast<Size>(group[h])] += weights[h];
            return *std::max_element(mass.begin(),mass.end());
        };
        auto oracle = [&](auto&& self, const Dist& weights, std::vector<Size> left,
                          Size pos, Size depth) -> Real {
            const Size q = left[pos];
            left.erase(left.begin() + static_cast<std::ptrdiff_t>(pos));
            Real total = 0;
            for (Size y = 0; y < k; ++y) {
                Dist next(weights);
                for (Size h = 0; h < n; ++h) next[h] *= table[q][h][y];
                Real value = accuracy(next);
                if (depth > 1)
                    for (Size j = 0; j < left.size(); ++j)
                        value = std::max(value,self(self,next,left,j,depth-1));
                total += value;
            }
            return total;
        };
        const Real baseline = accuracy(initial);
        for (Size d = 1; d <= std::min(nq,Size{3}); ++d) {
            calls = 0;
            auto r = solver.select_for_accuracy_plan(qs,label,d);
            check(r.best && r.evaluated == nq && r.turns == d && !r.timed_out);
            check(calls <= nq * (n-1));
            Dist gains;
            for (Size j = 0; j < nq; ++j)
                gains.push_back(oracle(oracle, initial, qs, j, d) - baseline);
            const Real optimum = std::ranges::max(gains);
            near(r.best->gain, optimum);
            near(r.best->gain,gains[r.best->index]);
            near(r.best->gain,r.best->score);
            if (trial % 2 == 0) {
                ActiveQuerySelector fixed(w, k, [&](Size h, Size q) {
                    const auto& row = table[q][h];
                    return static_cast<Size>(std::ranges::find(row, 1.0) - row.begin());
                });
                const auto plan = fixed.select_for_accuracy_plan(qs, label, d);
                check(plan.turns == d && plan.evaluated == nq);
                near(gains[plan.best->index], optimum);
                near(plan.best->gain, gains[plan.best->index]);
                if (d >= 2) check(plan.best->index == r.best->index && plan.best->gain == r.best->gain);
            }
            if (trial % 4 == 0) {
                const auto limited = solver.select_for_accuracy_plan(qs, label, d, {.time_limit_us=20});
                if (limited.best) {
                    check(limited.turns >= 1 && limited.turns <= d && limited.evaluated >= 1);
                    near(limited.best->gain, oracle(oracle, initial, qs, limited.best->index, limited.turns) - baseline);
                    if (!limited.timed_out) check(limited.evaluated == nq && limited.turns == d);
                } else check(limited.timed_out && !limited.turns && !limited.evaluated);
            }
            if (d == nq) check(r.best->index == 0);
        }
        check(std::equal(solver.weights().begin(), solver.weights().end(), initial.begin()));
    }

    // 第1問の回答によって最適な第2問が異なる。固定した2問より適応選択が有利。
    const std::array masks{3u, 1u, 4u};
    const std::array qs{0,1,2};
    auto label = [](Size h) { return h; };
    ActiveQuerySelector det(4,2,[&](Size h,int q){ return (masks[static_cast<Size>(q)] >> h) & 1U; });
    auto best = det.select_for_accuracy_plan(qs,label,2);
    check(best.best->index == 0 && best.turns == 2);
    near(best.best->gain,0.75L);
    const auto all = det.select_for_accuracy_plan(qs,label,99);
    check(all.best->index == 0 && all.evaluated == 3 && all.turns == 3);
    near(all.best->gain,0.75L);
    // 同じ内容の別の候補位置なら、仮説に条件付きで独立な繰り返し測定として扱う。
    ActiveQuerySelector noisy(2,2,[](Size h,int){return h == 0 ? .2 : .8;});
    auto repeated = noisy.select_for_accuracy_plan(std::array{1,1,1},label,3);
    near(repeated.best->gain,0.396L);
    auto empty = det.select_for_accuracy_plan(std::array<int,0>{},label,2,{.time_limit_us=0});
    check(!empty.best && !empty.timed_out && !empty.turns);
    auto expired = det.select_for_accuracy_plan(qs,label,2,{.time_limit_us=0});
    check(!expired.best && expired.timed_out && !expired.turns);
    auto trivial = det.select_for_accuracy_plan(qs,[](Size){return 7;},2);
    check(trivial.turns == 2 && trivial.evaluated == 3 && trivial.best->gain == 0);
    // モデルが前計算中に期限に達した場合も、完了候補を偽って報告しない。
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(15);
    ActiveQuerySelector slow(4,2,[&](Size h,int){ std::this_thread::sleep_until(end); return h%2; });
    auto timed = slow.select_for_accuracy_plan(qs,label,2,{.deadline=end});
    check(timed.timed_out && timed.evaluated == 0 && !timed.best && timed.turns == 0);
}

void numerical_edges() {
    const auto bit = [](Size h,int) {return h%2;};
    ActiveQuerySelector s(2,2,bit);
    constexpr double big = 8000.;
    check(s.observe_log_likelihood([&](Size h){return h ? big : -big;}));
    check(s.weights()[0]==0);
    check(s.observe_log_likelihood([&](Size h){return h ? -big : big;}));
    near(s.weights()[0],0.5);
    s.reset(std::array{std::numeric_limits<double>::max(),std::numeric_limits<double>::denorm_min()});
    check(s.weights()[1]==0);
    check(s.observe(0,1));
    near(s.weights()[1],1);
    s.reset(std::array{1.0,3.0});
    auto shifted = [](Size h){return h==0 ? 1e16 : 1e16+4;};
    near(s.select_for_squared_error(std::array{0},shifted).best->gain,3);
    auto tiny = [](Size h){return h==0 ? 0.0 : 1e-135;};
    near(s.select_for_squared_error(std::array{0},tiny).best->gain / 1e-270,0.1875);
    // 損失表の容量を超える行も、仮説を取りこぼさずに評価する。
    constexpr Size nh=1025, na=129;
    ActiveQuerySelector large(nh,2,bit);
    auto acts=std::views::iota(Size{0},na);
    const auto r=large.select_for_decision(std::array{0},acts,
        [](Size a,Size h){return static_cast<double>(a!=h%2);});
    near(r.best->gain,512.0L/1025);
}

// 行動と仮説の並べ替え、尺度の異なる利得、推奨順位を直接検査する。
void scale_and_order() {
    const std::array<double, 3> values{1e16, 0, 1};
    const std::array<double, 3> raw{1e-40, 1, 1};
    std::array<int, 3> order{0, 1, 2};
    const std::array qs{0, 1};
    do {
        std::array<double, 3> weights{};
        for (Size i = 0; i < 3; ++i) weights[i] = raw[static_cast<Size>(order[i])];
        auto predict = [&](Size h, int q) { return q != 0 && order[h] == 2; };
        ActiveQuerySelector s(weights, 2, predict);
        auto value = [&](Size h) { return values[static_cast<Size>(order[h])]; };
        const auto estimate = s.select_for_squared_error(qs, value);
        check(estimate.best->index == 1);
        near(estimate.best->gain, 0.25L);
        check(s.select_for_squared_error(std::array{0}, value).best->gain == 0);

        // 役に立たない高損失行動を、全ての順序で混ぜる。
        std::array<int, 3> actions{0, 1, 2};
        do {
            auto loss = [&](int a, Size h) {
                if (a == 0) return 1e20;
                return (a == 2) != (order[h] == 2) ? 1.0 : 0.0;
            };
            const auto decision = s.select_for_decision(qs, actions, loss);
            near(decision.best->gain, 0.5L);
            check(decision.best->index == 1);
            check(s.select_for_decision(std::array{0}, actions, loss).best->gain == 0);
        } while (std::next_permutation(actions.begin(), actions.end()));
    } while (std::next_permutation(order.begin(), order.end()));

    const double limit = 1e12;
    auto reveal = [](Size h, int q) { return q != 0 && h != 0; };
    ActiveQuerySelector s(std::array{3., 1.}, 2, reveal);
    auto extreme_loss = [&](int a, Size h) { return static_cast<Size>(a) == h ? -limit : limit; };
    near(s.select_for_decision(qs, qs, extreme_loss).best->gain / limit, 0.5);
    s.reset(std::array{1., 1e-30});
    const long double delta = 2.0L * limit;
    const long double variance = static_cast<long double>(s.weights()[1]) * delta * delta;
    auto extreme_value = [&](Size h) { return h == 0 ? -limit : limit; };
    near(s.select_for_squared_error(qs, extreme_value).best->gain / variance, 1);
}

// 非対称事前・中間の小さな証拠を伴う、大きさの異なる尤度の往復を検査する。
void evidence_precision() {
    ActiveQuerySelector s(std::array{1., 2., 3.}, 2, [](Size h, int) { return h != 0; });
    for (double evidence : {800., 4000., 32000.}) {
        s.reset(std::array{1., 2., 3.});
        check(s.observe_log_likelihood([&](Size h) { return h == 1 ? -evidence : 0.; }));
        check(s.weights()[1] == 0);
        check(s.observe_log_likelihood([](Size h) { return h == 1 ? -5. : 0.; }));
        check(!s.observe_log_likelihood([](Size) { return -std::numeric_limits<double>::infinity(); }));
        check(s.observe_log_likelihood([&](Size h) { return h == 1 ? evidence : 0.; }));
        near(s.weights()[1], 2 * std::exp(-5.L) / (4 + 2 * std::exp(-5.L)));
    }
    const auto bands = active_query::integer_bands(std::array{0, 1, 2},
        [](int lo, int) { return lo == 0 ? -110.F : 0.F; });
    near(bands[0] / std::exp(-110.L), 1);
}

// コピー不能なコールバック、費用だけで決まる場合、粗選別時の同点順を確認する。
void callback_contracts() {
    struct Model {
        bool operator()(Size h, int q) const { return (h == 1) && q == 1; }
        bool operator()(Size, int) { return false; }
    };
    ActiveQuerySelector s(2, 2, Model{});
    auto label = [ptr = std::make_unique<int>(1)](Size h) { return static_cast<int>(h) * *ptr; };
    auto loss = [ptr = std::make_unique<int>(1)](int a, Size h) { return a == static_cast<int>(h) ? 0 : *ptr; };
    const std::array qs{0, 1};
    check(s.select_for_target(qs, label).best->index == 1);
    check(s.select_for_accuracy(qs, label).best->index == 1);
    check(s.select_for_decision(qs, qs, loss).best->index == 1);
    check(s.observe(1, 1));
    check(s.weights()[1] == 1);

    // 仮説が1個でも費用を差し引き、候補位置と完了数を正しく返す。
    int costs = 0;
    auto fee = [&](int q) { ++costs; return 2.0 - q; };
    auto r = s.select_for_decision(qs, qs, loss, fee);
    check(r.evaluated == 2 && r.best->index == 1 && r.best->gain == 0 && r.best->score == -1);
    check(costs == 2);
    s.reset(std::array{1., 1.});
    r = s.select_for_decision(qs, std::array{0}, loss, fee);
    check(r.best->index == 1 && costs == 4);
    int calls = 0;
    ActiveQuerySelector noisy(4, 2, [&](Size h, int q) { ++calls; return 0.1 * (1 + q + static_cast<int>(h % 2)); });
    std::mt19937 rng(5);
    auto screened = noisy.select_screened(qs, 1, 1, rng);
    check(screened.screened == 2 && screened.evaluated == 1 && screened.best->index == 0);
    check(calls == 4);
    check(noisy.select_for_squared_error(qs, [](Size) { return 3; }).best->gain == 0);
    check(calls == 4);

    const std::array<int, 0> empty{};
    auto no_query = s.select_for_decision(empty, empty, loss, fee, {.time_limit_us = 0});
    check(!no_query.best && !no_query.timed_out && no_query.evaluated == 0 && costs == 4);
    ActiveQuerySelector one_answer(2, 1, [&](Size, int) { ++calls; return 0; });
    const auto cheap = one_answer.select_for_decision(qs, qs, loss, fee);
    check(cheap.best->index == 1 && cheap.best->gain == 0 && cheap.evaluated == 2);
    check(calls == 4 && costs == 6);
}

// 確定的な除外と丸めによる0を区別し、有限な対数重みが残る仮説を復活させる。
void sparse_posterior() {
    const std::array prior{0.0, 2.0, 1.0, 3.0, 0.0};
    ActiveQuerySelector s(prior, 3, [](Size h, int) { return h % 3; });
    for (double evidence : {1000.0, 100000.0}) {
        s.reset(prior);
        check(s.observe_log_likelihood([](Size h) { return h == 3 ? -INFINITY : 0.0; }));
        check(s.observe_log_likelihood([&](Size h) { return h == 2 ? -evidence : 0.0; }));
        check(s.weights()[2] == 0);
        const auto before = Dist(s.weights().begin(), s.weights().end());
        check(!s.observe_log_likelihood([](Size) { return -INFINITY; }));
        check(std::ranges::equal(before, s.weights()));
        check(s.observe_log_likelihood([&](Size h) { return h == 2 ? evidence : 0.0; }));
        near(s.weights()[1], 2.0L / 3);
        near(s.weights()[2], 1.0L / 3);
        check(s.weights()[0] == 0 && s.weights()[3] == 0 && s.weights()[4] == 0);
    }
}

// 型推論と実際の呼び出しで同じオーバーロードを使う。質問は常にconst参照で渡す。
void callback_overloads() {
    struct Model {
        double operator()(Size& h, const int& q) const { return q == 0 ? 0.5 : double(h % 2); }
        int operator()(Size&&, const int&) const { return 0; }
        int operator()(Size&, int&&) const { return 0; }
    };
    struct Fee {
        double operator()(const int&) const { return 0; }
        double operator()(int&&) const = delete;
    };
    ActiveQuerySelector s(8, 2, Model{});
    const auto qs = std::views::iota(0, 2);
    auto label = [](Size& h) { return h % 2; };
    near(s.select(std::array{0}).best->gain, 0);
    check(s.select(qs).best->index == 1);
    near(s.select_for_target(qs, label).best->gain, 1);
    near(s.select_for_accuracy_plan(qs, label, 2).best->gain, 0.5L);
    auto loss = [](int a, Size h) { return static_cast<Size>(a) != h % 2; };
    near(s.select_for_decision(qs, qs, loss, Fee{}).best->gain, 0.5L);
    std::mt19937 rng(7);
    const auto screened = s.select_screened(qs, 4, 1, rng);
    check(screened.best->index == 1 && screened.screened == 2);
    near(screened.best->gain, 1);

    // 仮説添字を左辺値でのみ受けるモデルも、情報利得と観測更新の双方で利用できる。
    ActiveQuerySelector ref(4, 2, [](Size& h, int) { return h % 2; });
    near(ref.select(qs).best->gain, 1);
    check(ref.observe(0, 1));

    // 参照に残るvolatile修飾も実際の呼び出しに合わせ、回答表の大きさを決める。
    struct Qualified {
        double operator()(Size, const int&) const { return 0.5; }
        std::array<double, 3> operator()(Size h, const volatile int&) const {
            return {double(h == 0), 0.0, double(h == 1)};
        }
    };
    volatile int question = 0;
    const std::span<volatile int> qualified(&question, 1);
    ActiveQuerySelector three(2, 3, Qualified{});
    near(three.select_for_squared_error(qualified, [](Size h) { return h; }).best->gain, 0.25L);
}

// 稀な仮説と回答の同時確率が小さい場合の二乗誤差の利得を解析解と照合する。
void rare_squared_error() {
    const std::array qs{0, 1};
    for (const auto [weight, probability, x] : {
            std::array{1e-30, 1e-35, 1e6}, std::array{1e-12, 1e-18, 1e7},
            std::array{1e-20, 1e-3, 1e-9}, std::array{0.0625, 1e-90, 1e12}}) {
        ActiveQuerySelector s(std::array{1., weight}, 2, [&](Size h, int q) {
            return h == 1 && q == 1 ? probability : 0.;
        });
        // 対象値が0とxの二仮説。回答1が得られたときだけ、仮説1に確定する。
        const Real w = s.weights()[1], m = w * probability;
        const Real d = (1 - w) * x;
        const Real expected = (m / (1 - m)) * d * d;
        const auto result = s.select_for_squared_error(qs, [&](Size h) { return h == 0 ? 0. : x; });
        check(result.best->index == 1);
        near(result.best->gain / static_cast<double>(expected), 1);
    }

    // 全仮説で同じ回答分布なら、大きな対象値でも利得は厳密に0。
    const std::array raw{2., 7., 13., 3., 1., 5., 12.};
    for (double x : {1e6, 1e12, 1e30}) {
        auto target = [x](Size h) { return h % 3 ? x : 0.; };
        ActiveQuerySelector binary(raw, 2, [](Size, int q) { return q ? 0.456 : 0.12345678901234; });
        ActiveQuerySelector dense(raw, 3, [](Size, int) { return std::array{0.21, 0.36, 0.43}; });
        check(binary.select_for_squared_error(qs, target).best->gain == 0);
        check(dense.select_for_squared_error(qs, target).best->gain == 0);
    }

    // 回答1の方が多く、回答0の確率差が 1-p の丸めで消える場合も元の差から計算する。
    {
        constexpr double p = 0.25;
        ActiveQuerySelector s(std::array{4., 1., 3.}, 2, [](Size h, int) {
            if (h == 2) return 1.;
            return h == 1 ? std::nextafter(p, 1.) : p;
        });
        auto value = [](Size h) { return std::array{1., -4., 0.}[h]; };
        const Real cov = -0.5L * (std::nextafter(p, 1.) - p);
        const Real m = (4 * p + std::nextafter(p, 1.) + 3) / 8;
        const auto r = s.select_for_squared_error(std::array{0}, value);
        near(r.best->gain / (cov * cov / (m * (1 - m))), 1);
    }

    // 二値確率がdoubleの1刻みだけ違う。仮説順を逆転しても解析解に一致する。
    const double p0 = 0.2, p1 = std::nextafter(p0, 1.0);
    for (const bool reverse : {false, true}) {
        const std::array weights{reverse ? 0.13 : 1., reverse ? 1. : 0.13};
        Size calls = 0;
        ActiveQuerySelector s(weights, 2, [&](Size h, int q) {
            ++calls;
            return q == 1 && h == static_cast<Size>(!reverse) ? p1 : p0;
        });
        auto target = [&](Size h) { return h == static_cast<Size>(!reverse) ? 1e100 : 0.; };
        const Real a = s.weights()[static_cast<Size>(reverse)], b = s.weights()[static_cast<Size>(!reverse)];
        const Real mean = (a * p0 + b * p1) / (a + b);
        const Real cov = a * b / (a + b) * (static_cast<Real>(p1) - p0) * 1e100L;
        const Real expected = cov * cov / ((a + b) * mean * (1 - mean));
        const auto result = s.select_for_squared_error(qs, target);
        check(result.best->index == 1 && calls == 4);
        near(result.best->gain / expected, 1);
    }
}

// 2成分の相関だけが変わる観測と、同じ候補列の分割・一括評価を照合する。
void joint_and_batches() {
    const std::array<std::array<double, 4>, 2> pattern{{{0.5, 0, 0, 0.5}, {0, 0.5, 0.5, 0}}};
    auto joint = [&](Size h, int q) -> const auto& { return pattern[q == 0 ? 0 : h]; };
    ActiveQuerySelector fine(2, 4, joint);
    ActiveQuerySelector coarse(2, 2, [&](Size h, int q) {
        const auto& p = joint(h, q);
        return p[2] + p[3];
    });
    const std::array queries{0, 1, 1};
    const auto all = fine.select(queries);
    const auto first = fine.select(std::span(queries).first(1));
    const auto next = fine.select(std::span(queries).subspan(1));
    check(all.best->index == 1 && next.best->index == 0 && first.best->gain == 0);
    near(all.best->gain, 1);
    near(all.best->gain, next.best->gain);
    near(coarse.select(queries).best->gain, 0);
    check(fine.observe(1, 1) && fine.weights()[1] == 1);

    // 更新だけで使う非constモデルも利用できる。
    ActiveQuerySelector update_only(2, 2, [n = 0](Size h, int) mutable { ++n; return h == 1; });
    check(update_only.observe(0, 0) && update_only.weights()[0] == 1);
}

// 稠密ラベルの添字化と比較ソートが、符号・値幅・間隔にかかわらず同じ分類を表すことを確認する。
void label_layouts() {
    const std::array<double, 7> w{0, 1, 4, 4, 2, 0, 3};
    const std::array keys{4, 2, 0, 3, 1, 4, 0};
    const std::array qs{0, 1, 2, 3};
    auto predict = [](Size h, int q) {
        return 0.05 * (1 + static_cast<int>((h * 5 + static_cast<Size>(q) * 7) % 17));
    };
    ActiveQuerySelector s(w, 2, predict);
    auto compact = [&](Size h) { return keys[h]; };
    auto high = [&](Size h) { return UINT64_MAX - 4U + static_cast<unsigned>(keys[h]); };
    auto low = [&](Size h) { return INT64_MIN + keys[h]; };
    const std::array<std::int64_t, 5> gap{INT64_MIN, -12, 30, INT64_MAX - 1, INT64_MAX};
    auto wide = [&](Size h) { return gap[static_cast<Size>(keys[h])]; };
    auto verify = [&](auto other) {
        for (int q : qs) {
            std::array one{q};
            near(s.select_for_target(one, compact).best->gain, s.select_for_target(one, other).best->gain);
            near(s.select_for_accuracy(one, compact).best->gain, s.select_for_accuracy(one, other).best->gain);
        }
        for (Size d = 1; d <= 3; ++d) {
            const auto a = s.select_for_accuracy_plan(qs, compact, d);
            const auto b = s.select_for_accuracy_plan(qs, other, d);
            near(a.best->gain, b.best->gain);
            check(a.best->index == b.best->index && b.turns == d);
        }
    };
    verify(high);
    verify(low);
    verify(wide);
    auto unique = [&](Size h) { return UINT64_MAX - h; };
    for (int q : qs) {
        // 各ラベルが一意のときの期待正答率を、各回答の最大同時確率から独立に求める。
        Real zero = 0, one = 0, prior = 0;
        for (Size h = 0; h < w.size(); ++h) {
            const Real p = predict(h, q), mass = s.weights()[h];
            zero = std::max(zero, mass * (1 - p));
            one = std::max(one, mass * p);
            prior = std::max(prior, mass);
        }
        near(s.select_for_accuracy(std::array{q}, unique).best->gain, zero + one - prior);
    }
    const auto flag = [&](Size h) { return keys[h] % 2 != 0; };
    near(s.select_for_target(qs, flag).best->gain,
         s.select_for_target(qs, [&](Size h) { return static_cast<int>(flag(h)); }).best->gain);
    // 極小値でも等重みとして初期化でき、元の支持外だった仮説も復帰する。
    s.reset(std::vector<double>(7, std::numeric_limits<double>::denorm_min()));
    for (double v : s.weights()) near(v, 1.0L/7);
    check(s.observe_log_likelihood([](Size h){ return h == 6 ? 0. : -INFINITY; }));
    near(s.weights()[6], 1);
}

// 仮説をまとめる境界、行動の圧縮、キャッシュの端数を事後リスクの直接計算と比較する。
void decision_blocks() {
    std::mt19937_64 rng(220733);
    struct Shape { Size n, a; };
    for (const auto [n, a] : std::array{Shape{7, 2}, Shape{8, 3}, Shape{9, 11},
             Shape{16, 2}, Shape{19, 13}, Shape{31, 33}, Shape{1330, 101}}) {
        std::vector<double> raw(n);
        for (Size h = 0; h < n; ++h)
            raw[h] = n > 100 || h % 5 != 0 ? static_cast<double>(1 + rng() % 100) : 0;
        const Dist prior = normalized(Dist(raw.begin(), raw.end()));
        Tensor pred(3, Matrix(n, Row(4)));
        for (auto& mat : pred) for (auto& row : mat) {
            for (double& p : row) p = static_cast<double>(1 + rng() % 10);
            const double sum = std::accumulate(row.begin(), row.end(), 0.0);
            for (double& p : row) p /= sum;
        }

        // モデルが全呼び出しで同じバッファを使っても、先に得た仮説の予測を正しく使う。
        std::array<double, 4> buffer;
        auto model = [&](Size& h, const int& q) -> const auto& {
            std::ranges::copy(pred[static_cast<Size>(q)][h], buffer.begin());
            return buffer;
        };
        ActiveQuerySelector solver(raw, 4, model);
        std::vector<Size> actions(a);
        std::iota(actions.begin(), actions.end(), 0);
        std::shuffle(actions.begin(), actions.end(), rng);
        const auto qs = std::views::iota(0, 3);
        for (const Size useful : std::array<Size, 3>{1, 2, a}) {
            Matrix losses(a, Row(n));
            for (Size j = 0; j < a; ++j) for (Size h = 0; h < n; ++h)
                losses[j][h] = static_cast<double>(rng() % 50) + (j < useful ? -30.0 : 60.0);
            auto risk = [&](const Dist& p) {
                Real best = std::numeric_limits<Real>::infinity();
                for (const auto& row : losses)
                    best = std::min(best, std::inner_product(p.begin(), p.end(), row.begin(), 0.0L));
                return best;
            };
            auto fee = [](int q) { return static_cast<double>(q) / 16; };
            auto loss = [&](Size j, Size h) { return losses[j][h]; };
            Real best = -std::numeric_limits<Real>::infinity();
            std::array<Real, 3> scores{};
            for (int q : qs) {
                const Size i = static_cast<Size>(q);
                scores[i] = reference(prior, pred[i], risk) - fee(q);
                const auto one = solver.select_for_decision(std::array{q}, actions, loss, fee);
                near(one.best->score, scores[i]);
                best = std::max(best, scores[i]);
            }
            const auto result = solver.select_for_decision(qs, actions, loss, fee);
            check(result.evaluated == scores.size());
            near(scores[result.best->index], best);
        }
    }
}

void debug_output() {
    ActiveQuerySelector solver(2, 2, [](Size h, int q) { return q == 0 ? 0 : static_cast<int>(h); });
    using Solver = decltype(solver);
    const std::array qs{0, 1};
    auto text = [](const auto& value) {
        std::ostringstream os;
        os << value;
        return os.str();
    };

    // 選択APIの戻り値を直接出力し、候補なしと時間切れも区別できる。
    check(text(solver.select(qs)) == "best={index=1, gain=1, score=1}, evaluated=2, timed_out=false");
    check(text(solver.select(std::array<int, 0>{})) == "best=none, evaluated=0, timed_out=false");
    check(text(solver.select(qs, {.time_limit_us=0})) == "best=none, evaluated=0, timed_out=true");
    check(text(solver.select_for_accuracy_plan(qs, [](Size h) { return h; }, 2)) ==
          "best={index=0, gain=0.5, score=0.5}, evaluated=2, timed_out=false, turns=2");

    // 粗評価の途中で得た推定値と、精査まで終えた結果を区別する。
    const Solver::ScreenedResult partial{{Solver::Choice{1, 0.25, 0.25}, 0, true}, 2};
    check(text(partial) == "best={index=1, gain=0.25, score=0.25}, evaluated=0, timed_out=true, screened=2, approximate=true");
    std::mt19937 rng(1);
    check(text(solver.select_screened(qs, 2, 1, rng)) ==
          "best={index=1, gain=1, score=1}, evaluated=2, timed_out=false, screened=0, approximate=false");

    // 小数の表示設定を尊重し、後続の出力に改行や書式変更を持ち込まない。
    const Solver::Result result{Solver::Choice{1, 0.25, -0.5}, 1, true};
    std::ostringstream os;
    os << std::fixed << std::setprecision(2) << result << " | " << *result.best << " | " << false;
    check(os.str() == "best={index=1, gain=0.25, score=-0.50}, evaluated=1, timed_out=true"
                      " | {index=1, gain=0.25, score=-0.50} | 0");
}

void deadlines() {
    using Clock = std::chrono::steady_clock;
    const std::array<int,0> empty{};
    const std::array qs{10,11,12};
    auto end = Clock::time_point::max();
    int slow = -1;
    auto model = [&](Size h, int q) {
        if (q == slow && h == 1) std::this_thread::sleep_until(end);
        return (static_cast<int>(h)+q) % 3;
    };
    ActiveQuerySelector s(80,3,model);
    const auto empty_result = s.select(empty,{.time_limit_us=0});
    check(!empty_result.timed_out && !empty_result.best && empty_result.evaluated == 0 && empty_result.index_or(7) == 7);
    const auto b = s.select(qs,{.time_limit_us=0,.deadline=end});
    check(b.timed_out && !b.best && b.evaluated == 0);
    for (int i = 0; i < 3; ++i) {
        slow = qs[static_cast<Size>(i)];
        end = Clock::now()+std::chrono::milliseconds(25);
        const auto r = s.select(qs,{.time_limit_us=1000000,.deadline=end});
        check(r.timed_out && r.evaluated == static_cast<Size>(i));
        check(r.best.has_value() == (i > 0));
        if (r.best) check(r.best->index < static_cast<Size>(i));
    }
    // 前計算中の打切りと過去の絶対期限。
    end = Clock::now()+std::chrono::milliseconds(20);
    auto loss = [&](int a,Size h) {
        if (a == 1 && h == 0) std::this_thread::sleep_until(end);
        return 1.0;
    };
    const auto d = s.select_for_decision(qs,std::array{0,1},loss,{.deadline=end});
    check(d.timed_out && !d.best && d.evaluated == 0);
    const auto t = s.select_for_target(qs,[](Size h){return h;},{.deadline=end});
    check(t.timed_out && !t.best);

    // 大きい回答列の取得中に期限を過ぎても、途中までの和を検査したり採用したりしない。
    std::array<double, 256> row{};
    row.back() = 1;
    ActiveQuerySelector many(2, row.size(), [&](Size, int) {
        std::this_thread::sleep_until(end);
        return std::span(row);
    });
    end = Clock::now() + std::chrono::milliseconds(5);
    const auto partial = many.select(qs, {.deadline=end});
    check(partial.timed_out && !partial.best && !partial.evaluated);
}

// 枝ごとに事後分布を正規化し、質問後の損失を直接最小化する全列挙との比較。
void plan_oracles() {
    std::mt19937 rng(107);
    for (int trial = 0; trial < 120; ++trial) {
        const Size n = 3 + rng() % 6, k = 2 + rng() % 2, nq = 3 + rng() % 3;
        const Size turns = 1 + rng() % 3;
        Row w(n), x(n), fees(nq);
        std::vector<Size> group(n), queries(nq);
        std::iota(queries.begin(), queries.end(), Size{0});
        std::shuffle(queries.begin(), queries.end(), rng);
        const std::array<Size, 3> actions{2, 0, 1};
        Matrix losses(3, Row(n));
        for (Size h = 0; h < n; ++h) {
            w[h] = h ? static_cast<double>(1 + rng() % 11) : 0;
            group[h] = rng() % 3;
            x[h] = static_cast<double>(rng() % 31) - 10;
            for (auto& row : losses) row[h] = static_cast<double>(rng() % 23) - 7;
        }
        Tensor table(nq, Matrix(n, Row(k)));
        for (Size q = 0; q < nq; ++q) {
            fees[q] = (static_cast<double>(rng() % 17) - 3) / 17;
            for (auto& row : table[q]) {
                if (trial % 3) for (double& p : row) p = static_cast<double>(rng() % 11);
                row[rng() % k] += 1;
                const double sum = std::accumulate(row.begin(), row.end(), 0.0);
                for (double& p : row) p /= sum;
            }
        }
        ActiveQuerySelector s(w, k, [&](Size h, Size q) -> const Row& { return table[q][h]; });
        auto label = [&](Size h) { return static_cast<int>(group[h]) - 100; };
        auto value = [&](Size h) { return x[h]; };
        auto loss = [&](Size a, Size h) { return losses[a][h]; };
        auto cost = [&](Size q) { return fees[q]; };
        Dist initial = normalized(Dist(w.begin(), w.end()));
        auto mean = [&](const Dist& p) { return std::inner_product(p.begin(), p.end(), x.begin(), 0.0L); };
        auto risk = [&](Size a, const Dist& p) {
            return std::inner_product(p.begin(), p.end(), losses[a].begin(), 0.0L);
        };
        auto minimum = [&](const Dist& p) { return std::min({risk(0, p), risk(1, p), risk(2, p)}); };
        const auto action = s.decide(actions, loss);
        near(action.expected_loss, minimum(initial));
        near(risk(actions[action.index], initial), minimum(initial));
        near(s.mean(value), mean(initial));
        for (Size q : queries) {
            const auto answer = s.answer_probabilities(q);
            check(answer.size() == k);
            for (Size y = 0; y < k; ++y) {
                Real p = 0;
                for (Size h = 0; h < n; ++h) p += initial[h] * table[q][h][y];
                near(answer[y], p);
            }
        }
        // 評価を受けた先頭の質問だけ固定し、以後は回答別に全候補を調べる。
        auto verify = [&](const auto& result, auto terminal, bool paid = false) {
            check(result.best && result.turns == turns && result.evaluated == nq && !result.timed_out);
            auto oracle = [&](auto&& self, const Dist& prior, std::vector<Size> left,
                              Size pos, Size depth) -> Real {
                const Size q = left[pos];
                left.erase(left.begin() + static_cast<std::ptrdiff_t>(pos));
                Real total = paid ? cost(q) : 0;
                for (Size y = 0; y < k; ++y) {
                    Dist next(prior);
                    for (Size h = 0; h < n; ++h) next[h] *= table[q][h][y];
                    const Real p = std::accumulate(next.begin(), next.end(), 0.0L);
                    if (!p) continue;
                    for (Real& v : next) v /= p;
                    Real best = std::numeric_limits<Real>::infinity();
                    if (depth == 1) best = terminal(next);
                    else for (Size j = 0; j < left.size(); ++j)
                        best = std::min(best, self(self, next, left, j, depth - 1));
                    total += p * best;
                }
                return total;
            };
            Dist scores(nq);
            for (Size i = 0; i < nq; ++i)
                scores[i] = terminal(initial) - oracle(oracle, initial, queries, i, turns);
            near(result.best->score, *std::max_element(scores.begin(), scores.end()));
            near(result.best->score, scores[result.best->index]);
            if (!paid) near(result.best->gain, result.best->score);
        };
        const auto info = s.select_plan(queries, turns);
        verify(info, entropy);
        // ラベルが一意なら、順番が逆でも仮説そのものと得られる情報は等しい。
        auto unique = [n](Size h) { return n - h; };
        const auto named = s.select_for_target_plan(queries, unique, turns);
        near(named.best->gain, info.best->gain);
        if (turns > 1) check(named.best->index == info.best->index);
        verify(s.select_for_target_plan(queries, label, turns), [&](const Dist& p) {
            Dist mass(3);
            for (Size h = 0; h < n; ++h) mass[group[h]] += p[h];
            return entropy(mass);
        });
        verify(s.select_for_squared_error_plan(queries, value, turns), [&](const Dist& p) {
            Real v = 0, m = mean(p);
            for (Size h = 0; h < n; ++h) v += p[h] * (x[h] - m) * (x[h] - m);
            return v;
        });
        verify(s.select_for_decision_plan(queries, actions, loss, turns), minimum);
        verify(s.select_for_decision_plan(queries, actions, loss, turns, cost), minimum, true);
        // どの仮説でも劣る行動と同じ行動の重複を混ぜ、全列挙による最適値と比較する。
        const std::array<Size, 6> more{3, 2, 0, 3, 1, 0};
        auto extra = [&](Size a, Size h) { return a == 3 ? 100. : loss(a, h); };
        verify(s.select_for_decision_plan(queries, more, extra, turns, cost), minimum, true);
        // 改善の可能性がある行動が多数ある場合も、全行動を個別に調べた結果と照合する。
        const Size a_count = 5 + Size(trial % 13);
        const auto candidates = std::views::iota(Size{0}, a_count);
        for (Size j = losses.size(); j < a_count; ++j) {
            Row row(n);
            for (Size h = 0; h < n; ++h) row[h] = static_cast<double>((h * 23 + j * 13 + h * j) % 27) - 9;
            losses.push_back(std::move(row));
        }
        verify(s.select_for_decision_plan(queries, candidates, loss, turns, cost), [&](const Dist& p) {
            Real best = risk(0, p);
            for (Size j = 1; j < a_count; ++j) best = std::min(best, risk(j, p));
            return best;
        }, true);
        for (Size h = 0; h < n; ++h) near(s.weights()[h], initial[h]);
    }
}

void plan_examples() {
    // 片方のビットだけでは排他的論理和は全く分からない。2問なら両方を調べられる。
    const std::array qs{2, 0, 1};
    auto bit = [](Size h, int q) { return (h >> q) & 1U; };
    auto label = [](Size h) { return (h == 1 || h == 2) ? -2 : 5; };
    const std::array actions{5, -2};
    auto loss = [&](int a, Size h) { return a != label(h); };
    ActiveQuerySelector s(4, 2, bit);
    const auto d = s.decide(actions, loss);
    check(d.index == 0 && s.most_likely_label(label) == -2);
    near(d.expected_loss, 0.5);
    near(s.select_for_decision(qs, actions, loss).best->gain, 0);
    const auto two = s.select_for_decision_plan(qs, actions, loss, 2);
    check(two.best->index == 1);
    near(two.best->gain, 0.5);
    near(s.select_for_target_plan(qs, label, 2).best->gain, 1);
    near(s.select_plan(qs, 2).best->gain, 2);
    near(s.select_for_squared_error_plan(qs, label, 2).best->gain, 12.25);
    near(s.select_for_target_plan(qs, [](Size) { return 0; }, 2).best->gain, 0);
    const auto all = s.select_plan(qs, 5);
    check(all.turns == 3 && all.best->index == 0);
    check(s.observe(0, 1) && s.observe(1, 0));
    check(s.decide(actions, loss).index == 1 && s.most_likely_label(label) == -2);
    near(s.mean(label), -2);
    check(s.answer_probabilities(0) == Row({0, 1}));
    Size calls = 0;
    auto fee = [&](int q) { ++calls; return q == 2 ? 8.0 : 1.0 + q; };
    const auto fixed = s.select_for_decision_plan(qs, actions, loss, 2, fee);
    check(calls == qs.size() && fixed.best->index == 1);
    near(fixed.best->score, -3);
    std::ostringstream out;
    out << d;
    check(out.str() == "{index=0, expected_loss=0.5}");
    s.reset(std::array{3., 0., 3., 4.});
    check(s.most_likely_label([](Size h) { return h == 3 ? 1 : -6; }) == -6);
    const auto empty = s.select_for_decision_plan(std::vector<int>{}, actions, loss, 2, {.time_limit_us=0});
    check(!empty.best && !empty.timed_out && empty.turns == 0);
    const auto expired = s.select_for_decision_plan(qs, actions, loss, 2, {.time_limit_us=0});
    check(!expired.best && expired.timed_out && expired.turns == 0);
    // 4通りの位置を特定。1問目で左右を判定し、左は費用1、右は費用2の質問を使う。
    const std::array choices{0, 1, 2, 3};
    auto miss = [](int a, Size h) { return Size(a) == h ? 0 : 100; };
    auto price = [](int q) { return std::array{0, 1, 2}[Size(q)]; };
    ActiveQuerySelector boxes(4, 2, [](Size h, int q) { return q == 0 ? h >= 2 : h == Size(q); });
    auto r = boxes.select_for_decision_plan(qs, choices, miss, 2, price);
    check(r.best->index == 1);
    near(r.best->gain, 75);
    near(r.best->score, 73.5);
    // 同じ質問内容が別の位置にあれば独立な再測定を計画できる。
    ActiveQuerySelector noisy(2, 2, [](Size h, int) { return h == 0 ? 0.25 : 0.75; });
    const std::array repeat{1, 1};
    near(noisy.select_plan(repeat, 2).best->gain, entropy({0.3125,0.1875,0.1875,0.3125}) - 2 * entropy({0.25,0.75}));
    const auto one = noisy.select_plan(repeat, 1);
    near(one.best->gain, noisy.select(repeat).best->gain);
    near(noisy.answer_probabilities(1)[1], 0.5);
    ActiveQuerySelector uninformative(std::array{1., 3., 7.}, 2, [](Size, int) { return 0.61; });
    auto large = [](Size h) { return h ? 1e12 : -1e12; };
    check(uninformative.select_for_squared_error_plan(qs, large, 2).best->gain == 0);
    check(uninformative.most_likely_hypothesis() == 2);
}

// 期待値の桁落ち、ラベルの同点規則、コールバック回数を検査する。
void posterior_precision() {
    const std::array actions{0, 1, 2};
    ActiveQuerySelector s(2, 2, [](Size h, int) { return h == 0; });
    // 期待損失は順に0、-1、5e29。第3行動が持つ負の損失で他の2行動の差を消さない。
    auto loss = [](int a, Size h) {
        if (a == 2) return h ? 2e30 : -1e30;
        return -static_cast<double>(a);
    };
    const auto best = s.decide(actions, loss);
    check(best.index == 1 && best.expected_loss == -1);
    s.reset(std::array{1., 1., 1.});
    auto value = [](Size h) { return std::array{1e30, 3., -1e30}[h]; };
    near(s.mean(value), 1);
    near(s.decide(actions, [&](int, Size h) { return value(h); }).expected_loss, 1);

    // 同率は最小ラベル。疎な添字でも各有効仮説のラベルを1回だけ取得する。
    s.reset(std::array{1., 2., 0., 3.});
    Size calls = 0;
    check(!s.most_likely_label([&](Size h) { ++calls; return h == 3; }));
    check(calls == 3 && s.most_likely_hypothesis() == 3);
    check(s.most_likely_label([](Size h) { return h == 3 ? -7 : -6; }) == -7);
    check(s.most_likely_label([](Size h) { return h == 3 ? INT_MIN : INT_MAX; }) == INT_MIN);
    check(s.most_likely_label([](Size) { return 17; }) == 17);
}

// 追加しても情報が増えない質問、費用控除後の得点、確定後の費用を検査する。
void plan_precision() {
    // p と 1-p の両方で隣り合う値の差が残る位置を使う。
    const double p = 0.625;
    ActiveQuerySelector s(2, 2, [p](Size h, int q) {
        return h && !q ? std::nextafter(p, 1.) : p;
    });
    auto x = [](Size h) { return h ? 1e100 : 0.; };
    for (bool reverse : {false, true}) {
        s.reset(reverse ? std::array{1., 0.13} : std::array{0.13, 1.});
        const auto one = s.select_for_squared_error(std::array{0}, x);
        const auto both = s.select_for_squared_error_plan(std::array{0, 1}, x, 2);
        near(both.best->gain / one.best->gain, 1);
    }
    ActiveQuerySelector bits(4, 2, [](Size h, int q) { return (h >> q) & 1U; });
    const double max = 1e9;
    auto loss = [max](int a, Size h) { return static_cast<Size>(a) == h ? -max : max; };
    const auto r = bits.select_for_decision_plan(std::array{0, 1}, std::array{0, 1, 2, 3}, loss,
                                                 2, [max](int) { return 0.625 * max; });
    near(r.best->score / max, 0.25);

    // 極小確率の積が0になった枝でも、他の枝の情報利得と二乗誤差の改善を失わない。
    std::array<int, 17> questions{};
    questions.front() = 1;
    ActiveQuerySelector rare(2, 2, [](Size h, int q) {
        if (q == 1) return h ? 0.75 : 0.25;
        return h ? 1e-320 : 2e-320;
    });
    near(rare.select_plan(questions, questions.size()).best->gain, 1 - entropy({0.25L, 0.75L}));
    auto bit = [](Size h) { return h; };
    near(rare.select_for_squared_error_plan(questions, bit, questions.size()).best->gain, 0.0625L);

    // ほぼ確定した事前分布でも、稀な仮説だけ回答分布が異なる質問には情報がある。
    constexpr double epsilon = 1e-30;
    ActiveQuerySelector tiny(std::array{epsilon, 1.}, 2, [](Size h, int q) {
        return h == 0 && q != 0 ? .75 : .25;
    });
    const std::array two{0, 1, 1};
    const auto gain = tiny.select_plan(two, 2);
    check(gain.best->index == 1);
    near(gain.best->gain / epsilon, std::log2(3.L));
    near(tiny.select_for_target_plan(two, bit, 2).best->gain / epsilon, std::log2(3.L));

    // 疎な枝の先頭が元の仮説0とは限らない。確率列でも確定回答と同じ情報量になる。
    ActiveQuerySelector reveal(std::array{1., epsilon}, 2, [](Size h, int) { return double(h); });
    near(reveal.select_plan(two, 2).best->gain / epsilon, -std::log2(epsilon));

    // 4ビットをすべて観測すると、提出可能な番号の個数だけ正解できる。行動数の端数も検査する。
    bits.reset(std::vector<double>(16, 1));
    auto wrong = [](Size a, Size h) { return a != h; };
    for (Size n = 2; n <= 16; ++n) {
        const auto ids = std::views::iota(Size{0}, n);
        const auto r4 = bits.select_for_decision_plan(std::array{0, 1, 2, 3}, ids, wrong, 4);
        near(r4.best->gain, static_cast<Real>(n - 1) / 16);
    }

    // 第1問で仮説が確定しても、指定した残り2問の最小費用を含める。
    bits.reset(std::array{1., 1.});
    auto miss = [](int a, Size h) { return static_cast<Size>(a) == h ? 0 : 100; };
    auto cost = [](int q) { return std::array{1., 4., -3., 7., 5.}[Size(q)]; };
    const auto optimal = bits.select_for_decision_plan(std::array{3, 2, 1, 4, 0}, std::array{0, 1}, miss, 3, cost);
    check(optimal.best->index == 1);
    near(optimal.best->gain, 50);
    near(optimal.best->score, 48);

    // 費用だけで決まるときも同点は元の候補順。最安の質問を先に使う必要はない。
    const std::array qs{4, 1, 3, 2, 0, 1};
    const auto fixed = bits.select_for_decision_plan(qs, std::array{1}, miss, 3, cost);
    check(fixed.best->index == 1 && fixed.best->gain == 0 && fixed.best->score == -2);
}

void screened_plans() {
    std::mt19937 rng(101);
    const std::array queries{5, 4, 0, 1, 2, 3};
    ActiveQuerySelector s(16, 2, [](Size h, int q) { return (h >> q) & 1U; });
    auto r = s.select_screened_plan(queries, 12, 3, 2, rng);
    check(r.turns == 2 && r.screened == 6 && r.evaluated == 3 && !r.approximate());
    check(r.best->index >= 2);
    near(r.best->gain, 2);
    std::ostringstream out;
    out << r;
    check(out.str().find("turns=2, screened=6") != std::string::npos);
    r = s.select_screened_plan(queries, 6, 1, 2, rng);
    check(r.evaluated == 2 && r.turns == 2);
    r = s.select_screened_plan(queries, 16, 2, 2, rng);
    check(r.screened == 6 && r.evaluated == 2 && r.best->index == 2);
    r = s.select_screened_plan(queries, 16, 6, 2, rng);
    check(!r.screened && r.evaluated == 6 && r.best->index == 2);
    r = s.select_screened_plan(queries, 6, 3, 1, rng);
    check(r.turns == 1 && r.screened == 6 && r.evaluated == 3);
    r = s.select_screened_plan(queries, 6, 2, 2, rng, {.time_limit_us=0});
    check(r.timed_out && !r.best && !r.turns && !r.approximate());

    // 全仮説で1問の評価を完了後、先読みの前計算で期限に達した場合は精査済みの値を使う。
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(25);
    Size visits = 0;
    ActiveQuerySelector delayed(16, 2, [&](Size h, int q) {
        if (++visits == 16 * queries.size() + 1) std::this_thread::sleep_until(end);
        return (h >> q) & 1U;
    });
    const auto timed = delayed.select_screened_plan(queries, 16, 3, 2, rng, {.deadline=end});
    check(timed.timed_out && timed.turns == 1 && !timed.approximate());
    check(timed.evaluated == queries.size() && timed.best->index == 2);
    near(timed.best->gain, 1);
}

}

int main() {
    active_query_test::examples();
    active_query_test::random_models();
    active_query_test::selection_stages();
    active_query_test::finite_horizon();
    active_query_test::plan_examples();
    active_query_test::plan_oracles();
    active_query_test::screened_plans();
    active_query_test::posterior_precision();
    active_query_test::plan_precision();
    active_query_test::numerical_edges();
    active_query_test::scale_and_order();
    active_query_test::evidence_precision();
    active_query_test::sparse_posterior();
    active_query_test::callback_contracts();
    active_query_test::callback_overloads();
    active_query_test::rare_squared_error();
    active_query_test::joint_and_batches();
    active_query_test::label_layouts();
    active_query_test::decision_blocks();
    active_query_test::debug_output();
    active_query_test::deadlines();
    std::cout << "active_query_selector: OK\n";
}
#endif
