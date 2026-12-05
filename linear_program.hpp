#pragma once
// 実数の線形計画を上下限付き単体法で解く。締切付きの初期候補生成、制約追加、反復求解に対応
// 重複係数の部分和、係数と座標の積、行和・目的が double の有限範囲の入力を想定。整数を厳密に渡す場合は絶対値 2^53 以下
// 検証には既定の丸めモードを使い、-ffast-math は使わない
// 実行可能判定は元単位で絶対1e-8 + 相対1e-10。最適判定と外向き丸めの任意境界は別々に検算する
// 時間はソフト締切。中断した表は次の solve で再開できる。メモリはおおむね 8 × 行数 × 変数数 バイト＋入力
#include <bits/stdc++.h>

namespace mixed_integer_linear_programming { class MixedIntegerLinearProgram; }

namespace linear_programming {

class LinearProgram {
    friend class mixed_integer_linear_programming::MixedIntegerLinearProgram;
public:
    static constexpr double inf = std::numeric_limits<double>::infinity();
    using Clock = std::chrono::steady_clock;
    struct Term {
        int var; double coef;
        // 変数IDと係数を比較する O(1)
        bool operator==(const Term&) const = default;
    };
    struct Options {
        std::int64_t time_limit_us = -1;
        std::optional<Clock::time_point> deadline = std::nullopt;
        bool want_bound = false;
    };
    enum class Status { Optimal, TimeLimit, Infeasible, Unbounded, NumericalFailure };
    struct Solution { std::vector<double> x; double objective; };
    struct Result {
        Status status;
        std::optional<Solution> feasible;
        std::optional<double> objective_bound;
    };

private:
    using V = std::vector<double>;
    using Terms = std::vector<Term>;
    using List = std::initializer_list<Term>;
    struct Box {
        double lo, hi;
        bool operator==(const Box&) const = default;
        double endpoint(double direction) const { return direction > 0 ? hi : lo; }
    };
    struct Row {
        Terms terms;
        Box box{}, scaled{};
        double scale = 1;
        bool exact = true;
        void set_bounds(Box b) {
            box = b;
            scaled = {b.lo * scale, b.hi * scale};
        }
    };
    static constexpr double eps = 1e-10;
    std::vector<Box> vars_;
    std::vector<Row> rows_;
    V cost_;
    double sense_ = -1, offset_ = 0, cost_scale_ = 1;
    std::vector<char> rounded_costs_; // 重複項の合算で丸めが生じた係数だけ印を付ける

    // s = A x の行活動量も変数に含め、基底変数 = -D × 非基底変数 の辞書を持つ
    std::vector<V> d_;
    std::vector<int> basic_, nonbasic_, position_, side_;
    V value_, reduced_;
    bool prepared_ = false, anchors_dirty_ = true, prices_dirty_ = true, phase_ = false;
    std::int64_t stalled_ = 0, iterations_ = 0;
    bool seed_tried_ = false, recovering_ = false, last_run_limited_ = false;
    int bound_stage_ = 0; // 0 は未計算、1 は探索前に検査済み、2 は最適基底でも検査済み
    Status status_ = Status::TimeLimit; // 未確定の間は次の solve で再開できる
    // Verified は全ての元制約で厳密に検算した Valid な点。制約の縮小を続けるときに使う
    enum class Candidate { None, CheckConstraints, Reprice, Valid, Verified };
    Candidate candidate_ = Candidate::None;
    V best_x_;
    // 積和の丸め残差を保持し、符号の異なる項や目的定数との相殺に備える
    struct Sum {
        double main = 0, error = 0;
        void product(double a, double b) {
            const double p = a * b, next = main + p;
            error += sum_error(main, p, next) + std::fma(a, b, -p);
            main = next;
        }
        double value(double offset = 0) const {
            const double s = main + offset;
            return s + (sum_error(main, offset, s) + error);
        }
    };
    Sum best_linear_;
    double bound_ = inf; // 最大化向き・目的定数なしの検証済み上界。未取得なら正の無限大

    int n() const { return static_cast<int>(vars_.size()); }
    int m() const { return static_cast<int>(rows_.size()); }
    int h() const { return static_cast<int>(basic_.size()); }
    static void valid_box(double lo, double hi) {
        assert(lo <= hi && lo < inf && hi > -inf);
        (void)lo; (void)hi;
    }
    static double power_scale(double largest) {
        return largest ? std::scalbn(1.0, std::clamp(std::ilogb(largest), -500, 500)) : 1;
    }
    static bool fits(double x, Box b) {
        if (!std::isfinite(x)) return false;
        const double tol = 1e-8 + 1e-10 * std::abs(x);
        return x >= b.lo - tol && x <= b.hi + tol;
    }
    // 有限な和の丸め残差を求める。絶対値の大きい項から引くと中間差も有限になる
    static double sum_error(double a, double b, double sum) {
        if (std::abs(a) < std::abs(b)) std::swap(a, b);
        return b - (sum - a);
    }
    template<class R> void for_terms(const R& input, auto emit, auto rounded) const {
        if constexpr (std::same_as<std::ranges::range_value_t<R>, Term>) {
            // ID順なら入力を直接走査する。並べ替えが必要な場合だけ作業用にコピーする
            auto merge = [&](const auto& sorted) {
                V residuals;
                auto add = [](double& total, double value) {
                    const double previous = total;
                    total += value;
                    return sum_error(previous, value, total);
                };
                auto it = std::ranges::begin(sorted);
                const auto end = std::ranges::end(sorted);
                while (it != end) {
                    Term t = *it++;
                    assert(0 <= t.var && t.var < n() && std::isfinite(t.coef));
                    // 同じ変数の項だけをまとめる。各加算の残差は小さい順に保つ
                    while (it != end && (*it).var == t.var) {
                        double value = (*it++).coef;
                        assert(std::isfinite(value));
                        std::size_t kept = 0;
                        for (double part : residuals) {
                            const double error = add(value, part);
                            if (error != 0) residuals[kept++] = error;
                        }
                        residuals.resize(kept);
                        const double error = add(t.coef, value);
                        if (error != 0) residuals.push_back(error);
                    }
                    // 大きい残差から戻し、表現できない和だけを保証計算から除く
                    while (!residuals.empty()) {
                        const double error = add(t.coef, residuals.back());
                        residuals.pop_back();
                        if (error == 0) continue;
                        rounded(t.var);
                        // 中点に残ったさらに小さな成分の符号まで考慮して丸める
                        if (!residuals.empty() && (residuals.back() > 0) == (error > 0)) {
                            const double twice = 2 * error, next = t.coef + twice;
                            if (next - t.coef == twice) t.coef = next;
                        }
                        residuals.clear();
                        break;
                    }
                    if (t.coef != 0) emit(t);
                }
            };
            if constexpr (std::ranges::forward_range<const R>) {
                if (std::ranges::is_sorted(input, {}, &Term::var)) return merge(input);
            }
            Terms sorted;
            if constexpr (std::ranges::sized_range<const R>) sorted.reserve(std::ranges::size(input));
            for (Term t : input) sorted.push_back(t);
            std::ranges::stable_sort(sorted, {}, &Term::var);
            merge(sorted);
        } else {
            // 密な入力の非ゼロ係数を直接渡す
            static_assert(std::is_arithmetic_v<std::ranges::range_value_t<R>> &&
                          !std::same_as<std::ranges::range_value_t<R>, bool>);
            assert(std::ssize(input) == n());
            int j = 0;
            for (auto value : input) {
                const double a = static_cast<double>(value);
                assert(std::isfinite(a));
                if (a != 0) emit(Term{j, a});
                ++j;
            }
        }
    }
    template<class R> Row make_row(const R& input, Box bounds) const {
        Row row;
        double largest = 0;
        if constexpr (std::same_as<std::ranges::range_value_t<R>, Term> && std::ranges::sized_range<const R>)
            row.terms.reserve(std::ranges::size(input));
        // 正規化後の係数から行の倍率を一度決める。辞書を作り直しても同じ倍率を使える
        auto append = [&](Term t) {
            row.terms.push_back(t);
            largest = std::max(largest, std::abs(t.coef));
        };
        for_terms(input, append, [&](int) { row.exact = false; });
        row.scale = 1 / power_scale(largest);
        row.set_bounds(bounds);
        return row;
    }
    static Clock::time_point deadline(const Options& opt) {
        auto end = opt.deadline.value_or(Clock::time_point::max());
        assert(opt.time_limit_us >= -1);
        if (opt.time_limit_us >= 0) {
            const auto now = Clock::now();
            const auto room = std::chrono::duration_cast<std::chrono::microseconds>(Clock::time_point::max() - now);
            if (opt.time_limit_us < room.count())
                end = std::min(end, now + std::chrono::microseconds(opt.time_limit_us));
        }
        return end;
    }
    static bool expired(Clock::time_point end) {
        return end != Clock::time_point::max() && Clock::now() >= end;
    }
    bool pending() const { return status_ == Status::TimeLimit; }
    bool has_best() const { return candidate_ >= Candidate::Valid; }
    void changed(Candidate next = Candidate::CheckConstraints) {
        if (has_best() || candidate_ == Candidate::Reprice)
            candidate_ = next;
        status_ = Status::TimeLimit; bound_ = inf; seed_tried_ = recovering_ = false;
        bound_stage_ = 0;
        iterations_ = stalled_ = 0;
    }
    void bounds_changed(Box old, Box next, auto contains_best) {
        anchors_dirty_ = true;
        // 縮小後も最適点が残れば、より強い目的境界を検算できるようにする。ほかの場合は再求解する
        if (status_ == Status::Optimal && old.lo <= next.lo && next.hi <= old.hi && contains_best())
            bound_stage_ = 0;
        else changed();
    }
    Box box(int id) const {
        return id < n() ? vars_[id] : rows_[id - n()].scaled;
    }
    bool exact_cost() const { return std::ranges::find(rounded_costs_, 1) == rounded_costs_.end(); }
    template<class R> bool objective(const R& ts, double off, double sign) {
        assert(std::isfinite(off));
        std::vector<char> rounded;
        auto mark = [&](int j) {
            if (rounded.empty()) rounded.resize(n());
            rounded[j] = 1;
        };
        V cost(n(), 0);
        for_terms(ts, [&](Term t) { cost[t.var] = t.coef; }, mark);
        if (sense_ == sign && rounded.empty() && exact_cost() && cost == cost_) {
            set_objective_offset(off);
            return false;
        }
        cost_.swap(cost); rounded_costs_.swap(rounded);
        offset_ = off; sense_ = sign; prices_dirty_ = true; changed(Candidate::Reprice);
        return true;
    }
    static double activity(const Row& row, std::span<const double> x) {
        Sum sum;
        for (Term t : row.terms)
            if (x[t.var] != 0) sum.product(t.coef, x[t.var]);
        return sum.value();
    }
    bool score(std::span<const double> x, Sum& value) const {
        value = {};
        for (int j = 0; j < n(); ++j)
            if (cost_[j] != 0) value.product(cost_[j], x[j]);
        return std::isfinite(value.value(offset_));
    }
    bool evaluate(std::span<const double> x, Sum& linear) const {
        if (std::ssize(x) != n()) return false;
        // 入力時の単位・変数順で変数域と制約を調べ、通過した点の目的だけを計算する
        for (int j = 0; j < n(); ++j)
            if (!fits(x[j], vars_[j])) return false;
        for (const Row& row : rows_) {
            if (row.exact && row.terms.empty()) {
                if (row.box.lo > 0 || row.box.hi < 0) return false;
            } else if (!fits(activity(row, x), row.box)) return false;
        }
        return score(x, linear);
    }
    bool repair(V& x) const {
        if (std::ssize(x) != n()) return false;
        // 古い解を新しい変数範囲に投影し、違反行に登場する変数だけを一様に縮める
        for (int j = 0; j < n(); ++j) x[j] = std::clamp(x[j], vars_[j].lo, vars_[j].hi);
        for (const Row& row : rows_) {
            const double value = activity(row, x);
            if (fits(value, row.box)) continue;
            if (value == 0) return false;
            const double factor = std::clamp(value, row.box.lo, row.box.hi) / value;
            if (!(factor >= 0 && factor <= 1)) return false;
            for (Term t : row.terms) x[t.var] *= factor;
        }
        return true;
    }
    // 目的だけを変更したときは、確認済みの点の制約を再走査せずに目的値を更新する
    void refresh_best() {
        if (candidate_ == Candidate::None || has_best()) return;
        const bool ok = candidate_ == Candidate::Reprice ? score(best_x_, best_linear_) : evaluate(best_x_, best_linear_);
        candidate_ = ok || (repair(best_x_) && evaluate(best_x_, best_linear_)) ? Candidate::Valid : Candidate::None;
    }
    bool better(Sum a, Sum b) const {
        return sense_ * ((a.main - b.main) + (a.error - b.error)) > 0;
    }
    void retain(std::span<const double> x, Sum linear, bool confirmed = false) {
        if (!confirmed && has_best() && !better(linear, best_linear_)) return;
        best_x_.assign(x.begin(), x.end());
        best_linear_ = linear;
        candidate_ = Candidate::Valid;
    }
    void complete_monotone(V x, const std::vector<int>& blocked) {
        // 安全な方向に有限端点がある変数をまとめて動かす
        for (int j = 0; j < n(); ++j) {
            if (blocked[j] == 1 && std::isfinite(vars_[j].lo)) x[j] = vars_[j].lo;
            if (blocked[j] == 2 && std::isfinite(vars_[j].hi)) x[j] = vars_[j].hi;
        }
        // 有限端点で足りない行は、必要な方向に限界がなく、行を1単位補う目的損失が最小の変数で満たす
        for (const Row& r : rows_) {
            double value = 0;
            Term unbounded{};
            double loss = inf;
            for (Term t : r.terms) {
                const int j = t.var;
                value += t.coef * x[j];
                if ((blocked[j] == 1 && vars_[j].lo == -inf) || (blocked[j] == 2 && vars_[j].hi == inf)) {
                    const double price = (blocked[j] == 1 ? 1 : -1) * sense_ * cost_[j] / std::abs(t.coef);
                    if (unbounded.coef == 0 || price < loss) {
                        loss = price;
                        unbounded = t;
                    }
                }
            }
            if (fits(value, r.box)) continue;
            if (unbounded.coef == 0) return;
            x[unbounded.var] += (std::clamp(value, r.box.lo, r.box.hi) - value) / unbounded.coef;
        }
        offer_solution(x);
    }
    void monotone_seed(V& x, Clock::time_point end) {
        // 各変数について、少なくとも一つの制約を厳しくする移動方向を記録する
        std::vector<int> blocked(n()); // ビット1は増加、ビット2は減少を禁止
        for (const Row& r : rows_) for (Term t : r.terms) {
            if (std::isfinite(r.box.hi)) blocked[t.var] |= t.coef > 0 ? 1 : 2;
            if (std::isfinite(r.box.lo)) blocked[t.var] |= t.coef > 0 ? 2 : 1;
        }
        complete_monotone(x, blocked);
        if (std::ranges::find(blocked, 3) == blocked.end()) return;

        // 相反する向きの制約を受ける変数を、各行の許容区間に向けて順に補正する
        for (int j = 0; j < n(); ++j) {
            const Box b = vars_[j];
            if (blocked[j] == 3 && std::isfinite(b.lo) && std::isfinite(b.hi))
                x[j] = std::midpoint(b.lo, b.hi);
        }
        const auto now = Clock::now();
        const auto cutoff = now + (end - now) / 3;
        // 残り時間の一部を使い、巡回ごとに歩幅を下げて行間の振動を抑える
        for (int pass = 0; pass < 16 && Clock::now() < cutoff; ++pass) {
            bool changed = false;
            for (const Row& row : rows_) {
                double value = 0, norm = 0;
                for (Term t : row.terms) {
                    value += t.coef * x[t.var];
                    if (blocked[t.var] == 3 && vars_[t.var].lo != vars_[t.var].hi)
                        norm += t.coef * t.coef;
                }
                const double gap = std::clamp(value, row.box.lo, row.box.hi) - value;
                if (gap == 0 || !(norm > 0)) continue;
                const double step = (6.0 / (4 + pass)) * gap / norm;
                if (!std::isfinite(step)) continue;
                for (Term t : row.terms) if (blocked[t.var] == 3) {
                    const Box b = vars_[t.var];
                    x[t.var] = std::clamp(x[t.var] + step * t.coef, b.lo, b.hi);
                }
                changed = true;
            }
            if (!changed) break;
        }
        // 単調な変数で残りの違反を補ってから、元のモデルで候補を検証する
        complete_monotone(std::move(x), blocked);
    }
    void seed_candidate(Clock::time_point end) {
        // 密なモデルでは、有限の改善側端点に向けて利益の大きい変数を優先して動かす
        std::size_t count = 0;
        for (const Row& row : rows_) count += row.terms.size();
        if (count > 16 * (vars_.size() + rows_.size())) {
            double top = 0;
            for (int j = 0; j < n(); ++j) {
                const Box b = vars_[j];
                const double target = b.endpoint(sense_ * cost_[j]);
                if (b.lo != b.hi && std::isfinite(target)) top = std::max(top, std::abs(cost_[j]));
            }
            if (top == 0) return;
            V x = best_x_;
            for (int j = 0; j < n(); ++j) {
                const double target = vars_[j].endpoint(sense_ * cost_[j]);
                if (vars_[j].lo == vars_[j].hi || !std::isfinite(target)) continue;
                const double weight = std::abs(cost_[j]) / top;
                x[j] = std::lerp(x[j], target, weight * weight);
            }
            if (repair(x)) offer_solution(x);
            return;
        }
        // 疎なモデルでは、変数に接続する行と現在の活動量を一度だけ集める
        struct Entry { int row; double coef; };
        // 列の長さを累積し、すべての項を1本の配列へ並べる
        std::vector<std::size_t> offsets(vars_.size() + 1);
        for (const Row& row : rows_) for (Term t : row.terms) ++offsets[t.var];
        std::partial_sum(offsets.begin(), offsets.end(), offsets.begin());
        std::vector<Entry> entries(offsets.back());
        V activity(m()), x = best_x_;
        // 各列の末尾から逆順に詰めると、offsets はそのまま各列の先頭位置になる
        for (int i = m(); i-- > 0;) {
            for (Term t : rows_[i].terms) {
                entries[--offsets[t.var]] = {i, t.coef};
                activity[i] += t.coef * x[t.var];
            }
        }
        auto column = [&](int j) {
            return std::span(entries).subspan(offsets[j], offsets[j + 1] - offsets[j]);
        };
        const auto start = Clock::now();
        const auto cutoff = start + (end - start) / 4;
        const int passes = prepared_ ? 1 : 4;
        const V origin = prepared_ ? V{} : x, initial_activity = prepared_ ? V{} : activity;
        // 利益方向に進める距離と、各行の残容量を消費する割合から優先度を求める
        auto assess = [&](int j, double& step) {
            const bool up = sense_ * cost_[j] > 0;
            step = up ? vars_[j].hi - x[j] : x[j] - vars_[j].lo;
            if (!(step > 0) || cost_[j] == 0) return 0.0;
            double norm = 0;
            for (auto [i, a] : column(j)) {
                const Box b = rows_[i].box;
                const double slack = up == (a > 0) ? b.hi - activity[i] : activity[i] - b.lo;
                if (!(slack > 0)) return 0.0;
                const double capacity = slack / std::abs(a);
                step = std::min(step, capacity);
                const double share = 1 / capacity;
                norm += share * share;
            }
            if (!(step > 0) || !std::isfinite(step)) return 0.0;
            return norm > 0 ? std::abs(cost_[j]) / std::sqrt(norm) : inf;
        };
        using Priority = std::pair<double, int>;
        std::vector<Priority> heap;
        heap.reserve(n());
        for (int pass = 0; pass < passes; ++pass) {
            double step = 0;
            for (int j = 0; j < n(); ++j) {
                const double score = assess(j, step);
                if (score > 0) heap.emplace_back(score, j);
            }
            std::ranges::make_heap(heap);
            // 先頭を再評価し、次点の8割を下回るときだけ戻す。近い候補はそのまま動かす
            while (!heap.empty()) {
                std::ranges::pop_heap(heap);
                const int j = heap.back().second;
                heap.pop_back();
                const double score = assess(j, step);
                if (!(score > 0)) continue;
                if (!heap.empty() && score < 0.8 * heap.front().first) {
                    heap.emplace_back(score, j);
                    std::ranges::push_heap(heap);
                    continue;
                }
                const double dx = sense_ * cost_[j] > 0 ? step : -step;
                x[j] += dx;
                for (auto [i, a] : column(j)) activity[i] += a * dx;
            }
            offer_solution(x);
            // 初回は候補を少し戻して別の配分も試す。既存基底の再最適化では1巡で探索に戻る
            if (pass + 1 == passes || Clock::now() >= cutoff) break;
            for (int j = 0; j < n(); ++j) x[j] = std::lerp(origin[j], x[j], 0.8);
            for (int i = 0; i < m(); ++i) activity[i] = std::lerp(initial_activity[i], activity[i], 0.8);
        }
    }
    void init() {
        // 最初は元変数を非基底、各行の活動量を基底にする
        d_.clear(); basic_.clear();
        nonbasic_.resize(n()); std::iota(nonbasic_.begin(), nonbasic_.end(), 0);
        position_.resize(n());
        for (int j = 0; j < n(); ++j) position_[j] = ~j;
        side_.assign(n(), 1); value_.resize(n()); reduced_.resize(n());
        // 持ち込み解や初期候補に近い側の境界から基底を作る
        if (has_best() && n() >= 96) {
            for (int j = 0; j < n(); ++j)
                if (vars_[j].hi - best_x_[j] < best_x_[j] - vars_[j].lo) side_[j] = -1;
        }
        iterations_ = stalled_ = 0;
        prepared_ = true; anchors_dirty_ = prices_dirty_ = true; phase_ = false;
    }
    void append_row(int i) {
        const Row& src = rows_[i];
        // 既存基底を保って行を追加し、基底変数の係数はその辞書行で置換する
        V row(n(), 0);
        double activity = 0;
        for (Term t : src.terms) {
            const int p = position_[t.var];
            const double a = t.coef * src.scale;
            activity += t.coef * value_[t.var];
            if (p < 0) row[~p] -= a;
            else subtract_scaled(row, d_[p], -a);
        }
        d_.push_back(std::move(row));
        basic_.push_back(n() + i); position_.push_back(i); value_.push_back(activity * src.scale);
    }
    void anchors() {
        // 前回の求解が完了し価格が有効なら、両端有限の変数を被約費用が示す端に置く
        // 自由変数はゼロ、片側のみ有限の変数はその端点に置く
        for (int j = 0; j < n(); ++j) {
            const int id = nonbasic_[j]; const Box b = box(id);
            if (b.lo == -inf) side_[j] = b.hi == inf ? 0 : -1;
            else if (b.hi == inf) side_[j] = 1;
            else if (!last_run_limited_ && !prices_dirty_ && !phase_ && std::abs(reduced_[j]) > eps)
                side_[j] = reduced_[j] > 0 ? -1 : 1;
            else if (side_[j] == 0) side_[j] = 1;
            value_[id] = side_[j] ? b.endpoint(-side_[j]) : 0;
        }
        // 基底式の定数項はゼロなので、右辺変更後も表を作り直す必要がない
        if (h() > 0) {
            V nonbasic_values(n());
            for (int j = 0; j < n(); ++j) nonbasic_values[j] = value_[nonbasic_[j]];
            for (int i = 0; i < h(); ++i) {
                double sum = 0;
                for (int j = 0; j < n(); ++j) sum -= d_[i][j] * nonbasic_values[j];
                value_[basic_[i]] = sum;
            }
        }
        anchors_dirty_ = false;
    }
    // 異なる行の連続領域を更新する。GCCが可変長の末尾を分けて自動ベクトル化できるようにする
    __attribute__((optimize("vect-cost-model=cheap")))
    static void subtract_scaled(V& dest, const V& src, double factor) {
        double* __restrict__ dst = dest.data();
        const double* __restrict__ from = src.data();
        const int size = static_cast<int>(src.size());
        #pragma GCC unroll 4
        for (int j = 0; j < size; ++j) dst[j] -= factor * from[j];
    }
    void price(bool compensate = false) {
        // 2の累乗で尺度をそろえ、元の目的を現在の基底から計算し直す
        if (prices_dirty_) {
            double largest = 0;
            for (double c : cost_) largest = std::max(largest, std::abs(c));
            cost_scale_ = power_scale(largest);
        }
        const double factor = sense_ / cost_scale_;
        auto cost = [&](int id) { return id < n() ? cost_[id] : 0.0; };
        std::vector<Sum> sums(compensate ? n() : 0);
        for (int j = 0; j < n(); ++j) {
            if (compensate) sums[j].main = cost(nonbasic_[j]);
            else reduced_[j] = factor * cost(nonbasic_[j]);
        }
        // 普段は連続した行を一括更新し、桁差の大きい目的の終了検算だけで丸め残差を保つ
        for (int i = 0; i < h(); ++i) {
            const double c = cost(basic_[i]);
            if (c == 0) continue;
            if (compensate) {
                for (int j = 0; j < n(); ++j) sums[j].product(-c, d_[i][j]);
            } else subtract_scaled(reduced_, d_[i], factor * c);
        }
        if (compensate)
            for (int j = 0; j < n(); ++j) reduced_[j] = factor * sums[j].value();
        phase_ = prices_dirty_ = false;
    }
    void pivot(int i, int j, int target_side) {
        const int leave = basic_[i], enter = nonbasic_[j];
        const double target = box(leave).endpoint(-target_side);
        V& row = d_[i];
        const double inv = 1.0 / row[j], delta = (value_[leave] - target) * inv;
        // ピボット行を正規化し、他の行の進入列を消去する
        for (double& a : row) a *= inv;
        row[j] = inv;
        for (int k = 0; k < h(); ++k) {
            if (k == i) continue;
            V& other = d_[k];
            const double factor = other[j];
            if (factor == 0) continue;
            value_[basic_[k]] -= factor * delta;
            subtract_scaled(other, row, factor);
            other[j] = -factor * inv;
        }
        // 目的行とIDの双方向対応を同じ操作で更新する
        const double r = reduced_[j];
        if (r != 0) {
            subtract_scaled(reduced_, row, r);
            reduced_[j] = -r * inv;
        }
        value_[enter] += delta; value_[leave] = target;
        basic_[i] = enter; nonbasic_[j] = leave;
        position_[enter] = i; position_[leave] = ~j; side_[j] = target_side;
        stalled_ = std::abs(delta) <= eps ? stalled_ + 1 : 0;
    }

    // 上向きの和・積。打切り境界の検証と最終証明だけに用いる
    static double add_up(double a, double b) {
        const double s = a + b;
        if (!std::isfinite(s)) return inf;
        return sum_error(a, b, s) > 0 ? std::nextafter(s, inf) : s;
    }
    static double mul_up(double a, double b) {
        if (a == 0 || b == 0) return 0;
        const double p = a * b;
        if (!std::isfinite(p)) return inf;
        if (std::abs(a) == 1 || std::abs(b) == 1) return p;
        if (std::abs(p) > 1e-270 && std::fma(a, b, -p) <= 0) return p;
        return std::nextafter(p, inf);
    }
    static double support(double a, Box b) {
        return mul_up(a, b.endpoint(a));
    }
    static bool contains(const Terms& terms, Box bounds, std::span<const double> point) {
        auto at_most = [&](double sign, double limit) {
            if (limit == inf) return true;
            double sum = 0;
            for (Term t : terms) sum = add_up(sum, mul_up(sign * t.coef, point[t.var]));
            return sum <= limit;
        };
        return at_most(1, bounds.hi) && at_most(-1, -bounds.lo);
    }
    // 境界を同じ単位にそろえて、点が全ての変数域と行を満たすことを検証する
    template<class Scale = std::identity>
    bool contains_point(std::span<const double> x, Scale scaled = {}) const {
        for (int j = 0; j < n(); ++j) {
            const Box b = scaled(vars_[j]);
            if (!(b.lo <= x[j] && x[j] <= b.hi)) return false;
        }
        for (const Row& row : rows_)
            if (!row.exact || !contains(row.terms, scaled(row.box), x)) return false;
        return true;
    }
    bool box_solution(Clock::time_point end) {
        if (!exact_cost()) return false;
        // 変数ごとに目的を最良にする端点を選ぶ。目的係数ゼロの変数には候補の値を使える
        V x(n());
        for (int j = 0; j < n(); ++j) {
            const Box b = vars_[j];
            if (cost_[j] == 0) x[j] = std::clamp(has_best() ? best_x_[j] : 0.0, b.lo, b.hi);
            else x[j] = b.endpoint(sense_ * cost_[j]);
            if (!std::isfinite(x[j])) return false;
        }
        // 全制約を丸め誤差込みで満たせば、変数の上下限による目的の限界に達している
        for (const Row& r : rows_) {
            if (!r.exact || expired(end) || !contains(r.terms, r.box, x)) return false;
        }
        Sum linear;
        if (!score(x, linear)) return false;
        best_linear_ = linear;
        best_x_ = std::move(x);
        candidate_ = Candidate::Verified;
        return true;
    }
    // 行活動量が基底にあるとき、その行の双対重みはゼロ
    double row_weight(int i) const {
        const int p = position_[n() + i];
        if (p >= 0) return 0;
        const double r = reduced_[~p];
        const Box b = rows_[i].box;
        if ((r < 0 && b.lo == -inf) || (r > 0 && b.hi == inf)) return 0;
        return r * cost_scale_ * rows_[i].scale;
    }
    // 行の寄与と列ごとの残差。変数域だけ変わる間は同じ双対重みを検算に使える
    struct Certificate {
        double rows = inf;
        V hi, neglo;
    };
    double support_bound(const Certificate& proof) const {
        double sum = proof.rows;
        const auto& hi = proof.hi;
        const auto& neglo = proof.neglo;
        // 残差の両端のうち、現在の変数域でより大きい目的寄与を足す
        for (int j = 0; j < n(); ++j) {
            if (!std::isfinite(hi[j]) || !std::isfinite(neglo[j])) return inf;
            sum = add_up(sum, std::max(support(hi[j], vars_[j]), support(-neglo[j], vars_[j])));
        }
        return sum;
    }
    // 目的上界または矛盾証明の上界を検証し、依頼時だけ目的の証明を保存する
    double upper(int count, std::span<const double> farkas = {}, Certificate* save = nullptr) const {
        const bool zero_cost = !farkas.empty();
        if (!zero_cost && !exact_cost()) return inf;
        double sum = 0;
        if (count == 0) {
            for (int j = 0; j < n(); ++j)
                sum = add_up(sum, support(sense_ * cost_[j], vars_[j]));
            return sum;
        }
        Certificate scratch;
        Certificate& proof = save ? *save : scratch;
        auto& hi = proof.hi;
        auto& neglo = proof.neglo;
        hi.resize(n()); neglo.resize(n());
        for (int j = 0; j < n(); ++j) {
            hi[j] = zero_cost ? 0 : sense_ * cost_[j]; neglo[j] = -hi[j];
        }
        // 目的を y・Ax と残差に分け、それぞれ元の上下限で上から押さえる
        for (int i = 0; i < count; ++i) {
            const double y = zero_cost ? farkas[i] : row_weight(i);
            if (y == 0) continue;
            if (!rows_[i].exact) return inf;
            sum = add_up(sum, support(y, rows_[i].box));
            for (Term t : rows_[i].terms) {
                hi[t.var] = add_up(hi[t.var], mul_up(-y, t.coef));
                neglo[t.var] = add_up(neglo[t.var], mul_up(y, t.coef));
            }
        }
        proof.rows = sum;
        return support_bound(proof);
    }
    bool optimal(std::span<const double> x) const {
        // 行と変数の上限・下限のうち、双対変数が指す側との隙間を元の単位で検算する
        V residual(n()), magnitude(n());
        double gap = 0, objective_size = 0;
        for (int j = 0; j < n(); ++j) {
            residual[j] = sense_ * cost_[j]; magnitude[j] = std::abs(cost_[j]);
            if (vars_[j].lo != vars_[j].hi) objective_size += std::abs(cost_[j] * x[j]);
        }
        auto check = [&](double q, double v, Box b, double mag) {
            if (!std::isfinite(q) || !std::isfinite(v)) return false;
            if (q == 0) return true;
            const double end = b.endpoint(q);
            if (!std::isfinite(end)) return std::abs(q) <= 1e-8 * mag;
            gap += std::abs(q * (end - v)); return true;
        };
        for (int i = 0; i < m(); ++i) {
            const double y = row_weight(i);
            if (y == 0) continue;
            double ax = 0;
            for (Term t : rows_[i].terms) {
                ax += t.coef * x[t.var];
                const double contribution = y * t.coef;
                residual[t.var] -= contribution; magnitude[t.var] += std::abs(contribution);
            }
            if (!check(y, ax, rows_[i].box, std::abs(y))) return false;
        }
        for (int j = 0; j < n(); ++j)
            if (!check(residual[j], x[j], vars_[j], magnitude[j])) return false;
        // 動かせない大きな利益係数だけで、実際の目的差の許容幅を広げない
        return std::isfinite(gap) && gap <= 1e-7 * (std::min(1.0, cost_scale_) + objective_size);
    }
    // 浮動小数点の証明候補を比例する小整数に直す。採否は呼び出し元で元モデルを検算して決める
    static bool integerize(V& y) {
        double divisor = 0;
        for (double a : y) divisor = std::max(divisor, std::abs(a));
        if (!(divisor > 0) || !std::isfinite(divisor)) return false;
        int common = 1;
        for (double a : y) {
            const double fraction = std::abs(a / divisor);
            if (fraction < eps) continue;
            double rest = fraction;
            int previous = 0, denominator = 1;
            // 連分数で簡単な分母を探し、共通分母を過大にしない
            while (std::abs(fraction * denominator - std::round(fraction * denominator)) > eps) {
                rest = 1 / (rest - std::floor(rest));
                if (!(rest < 1e7)) return false;
                const double next = previous + std::floor(rest) * denominator;
                if (next > 1e7) return false;
                previous = denominator; denominator = static_cast<int>(next);
            }
            const int d = denominator / std::gcd(denominator, common);
            if (common > 10000000 / d) return false;
            common *= d;
        }
        for (double& a : y) a = std::round(a / divisor * common);
        return true;
    }
    bool impossible(int row, int need) const {
        // 辞書の違反行から Farkas の重みを構成し、実行可能なら成立する 0 <= 上界 を検査する
        V y(m());
        for (int i = 0; i < m(); ++i) {
            const int p = position_[n() + i];
            const double a = p < 0 ? d_[row][~p] : static_cast<double>(p == row);
            y[i] = -need * a * rows_[i].scale;
        }
        return upper(m(), y) < 0 || (integerize(y) && upper(m(), y) < 0);
    }
    bool valid_ray(const V& dx) const {
        // 元の変数域・行を保ったまま進め、目的が真に改善する方向だけを採用する
        double neg_gain = 0, error = 0;
        for (int j = 0; j < n(); ++j) {
            if (!std::isfinite(dx[j])) return false;
            const double term = mul_up(-sense_ * cost_[j], dx[j]), next = neg_gain + term;
            if (!std::isfinite(next)) return false;
            error = add_up(error, sum_error(neg_gain, term, next));
            neg_gain = next;
        }
        // 有限の下限があれば減少できず、有限の上限があれば増加できない。変数域と行に同じ規則を使う
        return add_up(neg_gain, error) < 0 && contains_point(dx, [](Box b) {
            return Box{b.lo == -inf ? -inf : 0, b.hi == inf ? inf : 0};
        });
    }

    bool ray(int col, int dir) const {
        if (!exact_cost()) return false;
        V dx(n());
        for (int j = 0; j < n(); ++j) {
            const int p = position_[j];
            dx[j] = p < 0 ? (~p == col ? dir : 0) : -dir * d_[p][col];
        }
        return valid_ray(dx) || (integerize(dx) && valid_ray(dx));
    }

    // 点を共通分母で整数化し、元の全制約を内向きに丸めた域で検算する。成功時は分母を返す
    double rational_proof(V& numerator) const {
        numerator.push_back(1);
        if (!integerize(numerator)) return 0;
        const double den = numerator.back();
        numerator.pop_back();
        auto scaled = [&](Box b) {
            if (b.lo != -inf) b.lo = mul_up(b.lo, den);
            if (b.hi != inf) b.hi = -mul_up(-b.hi, den);
            return b;
        };
        return den > 0 && contains_point(numerator, scaled) ? den : 0;
    }
    bool ray_origin(std::span<const double> x, Sum linear) {
        if (contains_point(x)) {
            retain(x, linear, true);
            return true;
        }
        if (has_best() && contains_point(best_x_)) return true;
        // 例えば 3x=1 では x と 1 を同時に整数化し、分子1・分母3を元の行で検査する
        V numerator(x.begin(), x.end());
        const double den = rational_proof(numerator);
        if (den == 0) return false;
        for (double& a : numerator) a /= den;
        if (!evaluate(numerator, linear)) return false;
        retain(numerator, linear, true);
        return true;
    }

    // 最大化向きの内部境界に目的定数を安全な向きへ加え、利用者の最大化・最小化の向きに戻す
    std::optional<double> display_bound(double upper) const {
        const double value = offset_ == 0 ? upper : add_up(upper, sense_ * offset_);
        if (std::isfinite(value)) return sense_ * value;
        return std::nullopt;
    }
    void tighten_bound(int count, Certificate* proof = nullptr) {
        const double value = proof && std::isfinite(proof->rows) ? support_bound(*proof) : upper(count, {}, proof);
        bound_ = std::min(bound_, value);
    }

    // 長い退化が続いたときだけ変数ID順の選択に切り替える
    bool use_id_order() const { return stalled_ > (recovering_ ? 32 : std::max(64, m() + n())); }
    int leaving(int& need) const {
        int best = -1; double worst = 0;
        for (int i = 0; i < h(); ++i) {
            const int id = basic_[i]; const Box b = box(id); const double x = value_[id];
            const double v = std::max(b.lo - x, x - b.hi);
            if (v <= eps * (1 + std::abs(x))) continue;
            if (best < 0 || (use_id_order() ? id < basic_[best] : v > worst)) {
                best = i; worst = v; need = x < b.lo ? 1 : -1;
            }
        }
        return best;
    }
    int entering(int first, int last, bool feasibility_check = false) const {
        const double threshold = feasibility_check && !recovering_ ? eps : 0.0;
        int best = -1; double gain = threshold;
        for (int j = first; j < last; ++j) {
            const int id = nonbasic_[j];
            const double v = side_[j] ? side_[j] * reduced_[j] : std::abs(reduced_[j]);
            if (v > threshold && (best < 0 || (use_id_order() ? id < nonbasic_[best] : v > gain))) {
                // 現在の最良候補を更新できる列だけ、固定変数かどうかを調べる
                const Box b = box(id);
                if (b.lo == b.hi) continue;
                if (feasibility_check) return j;
                best = j; gain = v;
            }
        }
        return best;
    }
    int dual_column(int i, int need) const {
        int best = -1;
        double ratio = inf, strength = 0;
        for (int j = 0; j < n(); ++j) {
            const double p = -need * d_[i][j];
            const double motion = side_[j] ? side_[j] * p : std::abs(p);
            if (motion <= (recovering_ ? 0.0 : eps)) continue;
            const double r = std::max(0.0, -reduced_[j] / p);
            if (r < ratio || (r == ratio && (use_id_order() ? best < 0 || nonbasic_[j] < nonbasic_[best]
                                                            : std::abs(p) > strength))) {
                const Box b = box(nonbasic_[j]);
                if (b.lo == b.hi) continue;
                best = j; ratio = r; strength = std::abs(p);
            }
        }
        return best;
    }
    int primal_row(int j, int dir, int& target, double& step) const {
        const int enter = nonbasic_[j];
        step = std::abs(box(enter).endpoint(dir) - value_[enter]);
        int best = -1; double strength = 0;
        for (int i = 0; i < h(); ++i) {
            const double p = dir * d_[i][j];
            if (std::abs(p) <= (recovering_ ? 0.0 : eps)) continue;
            const int id = basic_[i];
            const double end = box(id).endpoint(-p);
            if (!std::isfinite(end)) continue;
            const double r = std::max(0.0, (value_[id] - end) / p);
            if (r < step || (r == step && (use_id_order() ? best < 0 || id < basic_[best] : std::abs(p) > strength))) {
                best = i; step = r; strength = std::abs(p); target = p > 0 ? 1 : -1;
            }
        }
        return best;
    }
    Status finish_point(int col, int dir) {
        const auto x = std::span(value_).first(n());
        bool checked_point = false;
        // 許容差内の微小違反でも、辞書の行が元モデルの矛盾を証明する場合がある
        for (int i = 0; i < h(); ++i) {
            const int id = basic_[i];
            const Box b = box(id);
            const int need = value_[id] < b.lo ? 1 : value_[id] > b.hi ? -1 : 0;
            if (need && dual_column(i, need) < 0) {
                if (!checked_point) {
                    // 実行可能点が一つでも証明できれば、残りの行からも矛盾証明は出ない
                    if (contains_point(x)) break;
                    V numerator(x.begin(), x.end());
                    if (rational_proof(numerator) > 0) break;
                    checked_point = true;
                }
                if (impossible(i, need)) return Status::Infeasible;
            }
        }
        Sum linear;
        if (!evaluate(x, linear)) return Status::NumericalFailure;
        // 終了判定の根拠とした点を返す。別の許容差内の候補に置き換えない
        if (col >= 0 && ray(col, dir) && ray_origin(x, linear)) return Status::Unbounded;
        const bool confirmed = col < 0 && optimal(x);
        retain(x, linear, confirmed);
        return confirmed ? Status::Optimal : Status::NumericalFailure;
    }
    Status run(Clock::time_point end) {
        if (!prepared_) init();
        // 既存の基底を先に現在の境界に合わせる。新行は元変数の活動値から直接追加できる
        if (anchors_dirty_) anchors();
        // 追加行の組み立ては行単位で再開できる
        while (h() < m()) {
            if (expired(end)) return Status::TimeLimit;
            append_row(h());
        }
        if (prices_dirty_) price();
        bool primal_ok = false;
        for (;;) {
            if (expired(end)) {
                offer_solution(std::span(value_).first(n()));
                return Status::TimeLimit;
            }
            int need = 0;
            const int i = primal_ok ? -1 : leaving(need);
            if (i >= 0) {
                // 双対実行可能なら直接修復。両側とも違反なら目的ゼロの実行可能化段階に入る
                if (!phase_ && entering(0, n(), true) >= 0) {
                    std::fill(reduced_.begin(), reduced_.end(), 0); phase_ = true;
                }
                // 実行可能化が長引いたら、現在の端点を基準に人工目的を付け直す
                if (phase_ && iterations_ == n() + m())
                    for (int k = 0; k < n(); ++k) reduced_[k] = -side_[k];
                const int j = dual_column(i, need);
                if (j < 0) return impossible(i, need) ? Status::Infeasible : Status::NumericalFailure;
                pivot(i, j, need);
            } else {
                primal_ok = true;
                if (phase_) price();
                // 各区間の被約費用が最大の列について進める距離を調べ、目的改善の大きい一手を選ぶ
                // 数値回復時と長い退化時は全列を一括で調べ、退化時のID順を保つ
                // 列が少ない場合は区間数を減らし、比率テストの追加負担を抑える
                const int parts = recovering_ || use_id_order() ? 1 : std::min(4, 1 + n() / 32);
                int j = -1, row = -1, target = 0;
                double step = 0;
                std::pair<double, double> best_score{-1, -1};
                auto consider = [&](int col) {
                    if (col < 0) return;
                    int side = 0;
                    double limit;
                    const int leave = primal_row(col, reduced_[col] > 0 ? 1 : -1, side, limit);
                    const double rate = std::abs(reduced_[col]);
                    const std::pair score{rate * limit, rate};
                    if (j < 0 || score > best_score) {
                        best_score = score; j = col; row = leave; target = side; step = limit;
                    }
                };
                const int width = n() / parts;
                for (int group = 0; group < parts; ++group)
                    consider(entering(group * width, group + 1 == parts ? n() : (group + 1) * width));
                // 桁差のある目的では、微小な利益を失っていないか元の係数で再確認する
                auto tiny_cost = [&](double c) { return c != 0 && std::abs(c) < eps * cost_scale_; };
                if (j < 0 && std::ranges::any_of(cost_, tiny_cost)) {
                    price(true);
                    consider(entering(0, n()));
                }
                if (j < 0) return finish_point(-1, 0);
                // 選んだ比率テストの結果を再利用し、基底交換か反対側への移動を行う
                const int dir = reduced_[j] > 0 ? 1 : -1;
                if (row >= 0) pivot(row, j, target);
                else if (std::isfinite(step)) {
                    const int id = nonbasic_[j];
                    const double end_value = box(id).endpoint(dir);
                    const double delta = end_value - value_[id];
                    for (int k = 0; k < h(); ++k) value_[basic_[k]] -= d_[k][j] * delta;
                    value_[id] = end_value; side_[j] = -dir; stalled_ = 0;
                } else {
                    return finish_point(j, dir);
                }
            }
            if (++iterations_ > 2000 + 64LL * (n() + m())) return Status::NumericalFailure;
        }
    }

public:
    // 非負変数を count 個持つモデルを作る O(count)
    explicit LinearProgram(int count = 0) {
        assert(count >= 0);
        vars_.assign(count, {0, inf}); cost_.assign(count, 0);
    }
    // 変数を追加してIDを返す 償却 O(1)
    int add_var(double lo = 0, double hi = inf) {
        valid_box(lo, hi); vars_.push_back({lo, hi}); cost_.push_back(0);
        prepared_ = false; changed(); return n() - 1;
    }
    // 両側制約を追加する 密 O(n)、疎 k 項は整列済み O(k)、他 O(k log k)
    template<class R = List> int add_row(const R& ts, double lo, double hi) {
        valid_box(lo, hi);
        const Row& row = rows_.emplace_back(make_row(ts, {lo, hi}));
        // 現在の最適点が新行も満たすなら、元の最適性と目的境界がそのまま成立する
        if (!(status_ == Status::Optimal && row.exact && contains(row.terms, row.box, best_x_))) changed();
        return m() - 1;
    }
    // 左辺が右辺以下の制約を追加する 密 O(n)、疎 O(k log k) 以下
    template<class R = List> int add_le(const R& ts, double rhs) { return add_row(ts, -inf, rhs); }
    // 左辺が右辺以上の制約を追加する 密 O(n)、疎 O(k log k) 以下
    template<class R = List> int add_ge(const R& ts, double rhs) { return add_row(ts, rhs, inf); }
    // 等式を追加する 密 O(n)、疎 O(k log k) 以下
    template<class R = List> int add_eq(const R& ts, double rhs) { return add_row(ts, rhs, rhs); }
    // 行の係数を置き換え、再検査が必要ならtrueを返す 密 O(n)、疎 O(k log k) 以下
    template<class R = List> bool set_row_terms(int i, const R& ts) {
        assert(0 <= i && i < m());
        Row row = make_row(ts, rows_[i].box);
        if (rows_[i].exact && row.exact && rows_[i].terms == row.terms) return false;
        rows_[i] = std::move(row);
        prepared_ = false; changed();
        return true;
    }
    // 最大化の目的全体を置き換える O(n + k log k) 以下
    template<class R = List> void maximize(const R& ts, double off = 0) { objective(ts, off, 1); }
    // 最小化の目的全体を置き換える O(n + k log k) 以下
    template<class R = List> void minimize(const R& ts, double off = 0) { objective(ts, off, -1); }
    // 目的の1係数を正確な値で上書きし、値または丸め情報が変わればtrueを返す O(1)
    bool set_objective_coefficient(int j, double c) {
        assert(0 <= j && j < n() && std::isfinite(c));
        const bool was_rounded = j < std::ssize(rounded_costs_) && std::exchange(rounded_costs_[j], 0);
        if (!was_rounded && cost_[j] == c) return false;
        cost_[j] = c; prices_dirty_ = true; changed(Candidate::Reprice);
        return true;
    }
    // 目的定数を変更する O(1)
    void set_objective_offset(double off) {
        assert(std::isfinite(off)); offset_ = off;
    }
    // 変数の上下限を変更する O(1)
    void set_var_bounds(int j, double lo, double hi) {
        assert(0 <= j && j < n()); valid_box(lo, hi);
        const Box old = vars_[j];
        if (old == Box{lo, hi}) return;
        vars_[j] = {lo, hi};
        bounds_changed(old, vars_[j], [&] { return lo <= best_x_[j] && best_x_[j] <= hi; });
    }
    // 行の上下限を変更し、値が変わればtrueを返す 通常O(1)、最適点の初回検算O(n+m+非ゼロ数)、以降の縮小はO(行の非ゼロ数)
    bool set_row_bounds(int i, double lo, double hi) {
        assert(0 <= i && i < m()); valid_box(lo, hi);
        Row& row = rows_[i];
        const Box old = row.box;
        if (old == Box{lo, hi}) return false;
        row.set_bounds({lo, hi});
        bounds_changed(old, row.box, [&] {
            // 最初の縮小では他の行も含めて厳密に確認し、以降は変更した行だけを検査する
            if (candidate_ == Candidate::Verified) return row.exact && contains(row.terms, row.box, best_x_);
            if (!contains_point(best_x_)) return false;
            candidate_ = Candidate::Verified;
            return true;
        });
        return true;
    }
    // 片側制約または等式の右辺を変更し、値が変わればtrueを返す set_row_bounds と同じ計算量（通常O(1)）
    bool set_rhs(int i, double rhs) {
        assert(0 <= i && i < m() && std::isfinite(rhs)); const Box b = rows_[i].box;
        assert(b.lo == b.hi || std::isfinite(b.lo) != std::isfinite(b.hi));
        return set_row_bounds(i, b.lo == -inf ? -inf : rhs, b.hi == inf ? inf : rhs);
    }
    // 候補を元モデルで検証し、最適・非有界の確定点を保ちつつ最良候補を保存する O(n + m + 非ゼロ数)
    bool offer_solution(std::span<const double> x) {
        refresh_best();
        Sum linear;
        if (!evaluate(x, linear)) return false;
        if (status_ == Status::Optimal || status_ == Status::Unbounded) return true;
        // 矛盾の証明と許容誤差内の候補が両立した場合は、通常の求解と同じ終了理由にする
        if (status_ == Status::Infeasible) status_ = Status::NumericalFailure;
        retain(x, linear);
        return true;
    }
private:
    Result solve_impl(Options options, Certificate* proof) {
        const auto end = deadline(options);
        // 実行可能領域から保証できる境界を探索前に保存する
        if (options.want_bound && bound_stage_ == 0 && !expired(end) &&
            (pending() || status_ == Status::Optimal)) {
            tighten_bound(0);
            // 右辺の変更前の行重みも有効。再求解が時間切れでも、新しい境界で検算した値を使える
            if (pending() && prepared_ && h() > 0 && !phase_ && !prices_dirty_ && !expired(end))
                tighten_bound(h(), proof);
            bound_stage_ = 1;
        }
        // 初回の辞書を作る前に、変数の端点で最適性まで確定する場合を処理する
        if (pending() && !prepared_ && !seed_tried_ && !expired(end) && box_solution(end))
            status_ = Status::Optimal;
        if (pending() && !expired(end)) {
            refresh_best();
            if (!seed_tried_) {
                seed_tried_ = true;
                if (!has_best()) {
                    V x(n());
                    for (int j = 0; j < n(); ++j) x[j] = std::clamp(0.0, vars_[j].lo, vars_[j].hi);
                    if (!offer_solution(x) && vars_.size() + rows_.size() >= 96 && !expired(end))
                        monotone_seed(x, end);
                }
                // 前回の基底で解き切れた場合はすぐ再最適化し、時間切れだったモデルの編集では候補も改善する
                if (has_best() && (!prepared_ || last_run_limited_) && n() >= 96 && !expired(end))
                    seed_candidate(end);
            }
            if (!expired(end)) {
                // ここから基底が変わり得るので、前の基底の検算結果を破棄する
                if (proof) proof->rows = inf;
                Status s = run(end);
                if (s == Status::NumericalFailure && !recovering_) {
                    // 一度だけ元データに戻り、退化時のピボット順を早めに切り替えて再検証する
                    prepared_ = false; recovering_ = true;
                    s = !expired(end) ? run(end) : Status::TimeLimit;
                }
                if (s == Status::Infeasible && has_best()) s = Status::NumericalFailure;
                status_ = s;
                last_run_limited_ = pending();
            }
        }
        // 丸め誤差込みで証明できた境界だけを返す。検算費用は依頼時のみ発生する
        const bool bounded_status = status_ == Status::Optimal || pending();
        if (options.want_bound && status_ == Status::Optimal && bound_stage_ < 2 && !expired(end)) {
            if (prepared_ && h() > 0) tighten_bound(h(), proof);
            bound_stage_ = 2;
        }
        Result result{status_, std::nullopt, std::nullopt};
        if (options.want_bound && bounded_status) result.objective_bound = display_bound(bound_);
        if (has_best()) result.feasible.emplace(best_x_, best_linear_.value(offset_));
        return result;
    }
public:
    // 現在のモデルを締切付きで解く 密ピボット k 回で O(kmn)、準備・検算は別途、結果コピー O(n)
    Result solve(Options options) { return solve_impl(options, nullptr); }
    // 制限時間なしで解く 密ピボット k 回で O(kmn)、準備・検算は別途、結果コピー O(n)
    Result solve() { return solve(Options{}); }
};

// 終了状態を列挙子名で表示する O(1)
inline std::ostream& operator<<(std::ostream& os, LinearProgram::Status status) {
    using enum LinearProgram::Status;
    switch (status) {
        case Optimal:          return os << "Optimal";
        case TimeLimit:        return os << "TimeLimit";
        case Infeasible:       return os << "Infeasible";
        case Unbounded:        return os << "Unbounded";
        case NumericalFailure: return os << "NumericalFailure";
    }
    return os << "Unknown";
}

// 目的値と変数の先頭20個を表示し、残りがあれば省略件数を添える O(min(n, 20))
inline std::ostream& operator<<(std::ostream& os, const LinearProgram::Solution& solution) {
    const auto& x = solution.x;
    const auto shown = std::min<std::size_t>(x.size(), 20);
    os << "{objective=" << solution.objective << ", x=[";
    for (std::size_t i = 0; i < shown; ++i) {
        if (i != 0) os << ", ";
        os << x[i];
    }
    if (shown < x.size()) os << ", ... (+" << x.size() - shown << ')';
    return os << "]}";
}

// 終了状態・目的境界・実行可能解を1行で表示し、未取得の項目は none とする O(min(n, 20))
inline std::ostream& operator<<(std::ostream& os, const LinearProgram::Result& result) {
    os << "{status=" << result.status << ", objective_bound=";
    if (result.objective_bound) os << *result.objective_bound;
    else os << "none";
    os << ", feasible=";
    if (result.feasible) os << *result.feasible;
    else os << "none";
    return os << '}';
}
} // namespace linear_programming

#if __INCLUDE_LEVEL__ == 0
// このヘッダを直接コンパイルした場合だけ、公開APIと再最適化の照合テストを実行する
namespace {
using LP = linear_programming::LinearProgram;
using Status = LP::Status;
void require(bool ok, std::string_view message) {
    if (!ok) { std::cerr << "テスト失敗: " << message << '\n'; std::abort(); }
}
void expect(const LP::Result& r, double objective) {
    require(r.status == Status::Optimal && r.feasible.has_value(), "最適解の返却");
    require(std::abs(r.feasible->objective - objective) <= 1e-7 * (1 + std::abs(objective)), "目的値");
}
void debug_output() {
    std::ostringstream statuses;
    statuses << Status::Optimal << ' ' << Status::TimeLimit << ' ' << Status::Infeasible << ' '
             << Status::Unbounded << ' ' << Status::NumericalFailure;
    require(statuses.str() == "Optimal TimeLimit Infeasible Unbounded NumericalFailure", "終了状態の表示");

    // 解と境界は独立した任意項目。値ゼロの境界や空の解も区別する
    for (bool has_bound : {false, true}) for (bool has_solution : {false, true}) {
        LP::Result result{Status::TimeLimit, std::nullopt, std::nullopt};
        if (has_bound) result.objective_bound = 0;
        if (has_solution) result.feasible = LP::Solution{{}, 0};
        std::ostringstream os;
        os << result << '!';
        const std::string expected = std::string("{status=TimeLimit, objective_bound=") + (has_bound ? "0" : "none")
                                   + ", feasible=" + (has_solution ? "{objective=0, x=[]}" : "none") + "}!";
        require(os.str() == expected, "任意項目と連続出力");
    }

    // 20個ちょうどでは全件、21個以上では最後に省略した個数だけを付ける
    const std::string first20 = "0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19";
    for (std::size_t size : {20u, 21u, 1000u}) {
        LP::Solution s{std::vector<double>(size), 3.5};
        std::iota(s.x.begin(), s.x.end(), 0.);
        std::ostringstream os;
        os << s;
        const auto tail = size > 20 ? ", ... (+" + std::to_string(size - 20) + ")" : "";
        require(os.str() == "{objective=3.5, x=[" + first20 + tail + "]}", "変数の表示上限");
    }
}
void public_api() {
    LP empty;
    expect(empty.solve(), 0);
    const int empty_row = empty.add_eq({}, 1);
    require(empty.solve().status == Status::Infeasible, "0変数の矛盾");
    empty.set_rhs(empty_row, 0);
    expect(empty.solve(), 0);
    require(empty.add_var(-LP::inf, LP::inf) == 0, "先頭変数");
    empty.minimize({{0, 2}});
    const auto unbounded = empty.solve({.want_bound = true});
    require(unbounded.status == Status::Unbounded && unbounded.feasible && !unbounded.objective_bound, "非有界");
    empty.set_var_bounds(0, -LP::inf, -2);
    empty.maximize({{0, 1}}, 3);
    expect(empty.solve(), 1);

    LP lp(2);
    require(lp.add_var(2, 2) == 2, "追加した変数ID");
    std::vector<int> dense{1, 1, 0};
    const int cap = lp.add_le(dense, 5);
    dense[0] = 9;
    const int lower = lp.add_ge({{1, 1}}, 1);
    const int eq = lp.add_eq({{1, 2}, {1, -2}, {2, 1}}, 2);
    const int both = lp.add_row(std::array{1., 0., 0.}, 0, 4);
    require(cap == 0 && lower == 1 && eq == 2 && both == 3, "制約ID");
    const std::array costs{3, 2, 0};
    lp.maximize(std::span(costs), -1);
    auto old = lp.solve({.want_bound = true});
    expect(old, 13);
    require(old.objective_bound == 13., "有限上界");
    require(!lp.solve().objective_bound, "境界省略");
    require(lp.solve({.time_limit_us = 0, .want_bound = true}).objective_bound == 13., "キャッシュした境界");
    lp.set_objective_offset(9);
    expect(lp.solve({.time_limit_us = 0}), 23);
    lp.set_rhs(lower, 2);
    lp.set_rhs(cap, 4);
    lp.set_rhs(eq, 2);
    expect(lp.solve(), 19);
    lp.set_row_bounds(both, -LP::inf, LP::inf);
    lp.set_row_terms(cap, std::vector<LP::Term>{{2, 1}, {1, 1}, {0, 2}});
    expect(lp.solve(), 13);
    lp.set_rhs(cap, 8);
    lp.set_objective_coefficient(0, -1);
    expect(lp.solve(), 21);
    lp.minimize({{0, 1}, {1, 2}}, -6);
    const auto low = lp.solve({.want_bound = true});
    expect(low, -2);
    require(low.objective_bound == -2., "最小化の下界");
    require(old.feasible->objective == 13. && old.feasible->x[0] == 4., "以前の結果の所有権");
    lp.set_var_bounds(1, 0, 0);
    require(lp.solve().status == Status::Infeasible, "固定で矛盾");
    lp.set_var_bounds(1, 0, LP::inf);
    expect(lp.solve(), -2);
    require(lp.add_var(3, 3) == 3, "変数追加で再構築");
    lp.set_objective_coefficient(3, 2);
    expect(lp.solve(), 4);

    LP p(1);
    p.maximize({{0, 1}}, 1e15);
    int row = p.add_le({{0, 1}}, 4);
    std::array<double, 1> x{3};
    require(p.offer_solution(x), "候補採用");
    x[0] = 1;
    require(p.offer_solution(x), "劣る実行可能候補");
    x[0] = 5;
    require(!p.offer_solution(x), "制約違反の候補");
    x[0] = std::numeric_limits<double>::quiet_NaN();
    require(!p.offer_solution(x) && !p.offer_solution({}), "非有限値と寸法違反");
    auto cached = p.solve({.time_limit_us = 0});
    require(cached.status == Status::TimeLimit && cached.feasible && cached.feasible->x[0] == 3., "予算0の候補");
    p.set_rhs(row, 2);
    auto past = LP::Clock::now() - std::chrono::seconds(1);
    require(!p.solve({.time_limit_us = 100000, .deadline = past}).feasible, "変更後の古い候補の失効");
    auto z = p.solve();
    require(z.feasible && z.feasible->x[0] == 2., "大きい定数でも最良の変数を選ぶ");
    p.add_ge({{0, 1}}, 3);
    require(p.solve().status == Status::Infeasible, "追加制約で矛盾");

    LP dup(1);
    dup.set_var_bounds(0, 1, 1);
    dup.maximize({{0, 1}, {0, std::ldexp(1., -60)}});
    auto rounded = dup.solve({.want_bound = true});
    expect(rounded, 1);
    require(!rounded.objective_bound, "合算に丸めがあるときの証明");
    dup.maximize({{0, 1}});
    dup.add_eq({{0, 1}, {0, std::ldexp(1., -60)}}, 1);
    require(dup.solve({.want_bound = true}).objective_bound == 1., "行の丸めと独立した箱境界");
    dup.set_row_terms(0, {{0, 1}});
    require(dup.solve({.want_bound = true}).objective_bound == 1., "再設定した正確な行");

    // 通常の比率テストで落ちる小さいピボットも、非有界を証明できなければ再試行する
    LP ill(2);
    ill.set_var_bounds(1, 0, 0);
    ill.add_le({{0, 1e-13}, {1, 1.}}, 1);
    ill.maximize({{0, 1}});
    expect(ill.solve(), 1e13);

    LP tiny(2);
    tiny.add_le({{0, 1e-8}, {1, 2e-8}}, 8e-8);
    tiny.add_le({{0, 1e6}}, 4e6);
    tiny.maximize(std::array{1e-10, 1e-10});
    auto scaled = tiny.solve();
    require(scaled.status == Status::Optimal && std::abs(scaled.feasible->objective - 6e-10) < 1e-18, "単位変更");
}

void certified_results() {
    // 持ち込み解は許容差内でも、その目的が最適性を確認した点の目的を超えることがある
    LP fixed(2);
    fixed.set_var_bounds(0, 0, 0);
    fixed.set_var_bounds(1, 0, 1);
    fixed.maximize(std::array{1e12, 1.});
    require(fixed.offer_solution(std::array{9e-9, 0.}), "許容差内の候補");
    auto r = fixed.solve({.want_bound = true});
    expect(r, 1);
    require(r.feasible->x[0] == 0 && r.objective_bound == 1., "確認した点と境界");
    require(fixed.offer_solution(std::array{9e-9, 1.}), "終了後の候補検査");
    expect(fixed.solve({.time_limit_us = 0}), 1);
    fixed.set_var_bounds(0, 0, 1);
    expect(fixed.solve(), 1e12+1);
    fixed.set_var_bounds(0, 0, 0);
    expect(fixed.solve(), 1);

    // 大きな係数の変数が行制約で動かせない場合にも、残りの利益1を取り逃がさない
    LP blocked(2);
    blocked.set_var_bounds(1, 0, 1);
    blocked.add_le({{0,1}}, 0);
    blocked.maximize(std::array{1e12, 1.});
    expect(blocked.solve(), 1);

    // 矛盾の証明と許容差内の点を、どちらの順番で得ても結果の状態を一致させる
    for (bool first : {false, true}) {
        LP p(1);
        p.add_ge({{0, 1}}, 1 + 5e-9);
        p.add_le({{0, 1}}, 1);
        if (!first) require(p.solve().status == Status::Infeasible, "矛盾証明");
        require(p.offer_solution(std::array{1.}), "矛盾する境界の許容差内");
        const auto result = p.solve({.want_bound = true});
        require(result.status == Status::NumericalFailure && result.feasible && !result.objective_bound,
                "終了理由と候補の整合");
    }
    // 整数に比例する方向と、価格付け閾値より弱くても無限に進める方向
    for (int a = 2; a < 20; ++a) for (int b = 1; b < 12; ++b) {
        LP p(2);
        p.add_eq(std::array{a, -b}, 0);
        p.minimize({{0, -1}});
        require(p.solve().status == Status::Unbounded, "有理数の非有界方向");
    }
    LP ray(2);
    ray.add_le(std::array{1, -1}, 0);
    ray.maximize(std::array{1., -1.+1e-12});
    require(ray.solve().status == Status::Unbounded, "小さな正の改善方向");
    ray.set_var_bounds(1, 0, 1);
    require(ray.solve().status == Status::Optimal, "有限の端点を持つ方向");
    ray.set_var_bounds(1, 0, LP::inf);
    ray.maximize(std::array{1., -1.});
    expect(ray.solve(), 0);

    // 合算が不正確な行を使う証明だけが失効し、変数の上限による証明は利用できる
    LP d(1);
    d.add_le({{0, .1}, {0, .2}}, 4);
    d.maximize({{0, 1}});
    require(!d.solve({.want_bound = true}).objective_bound, "不正確な行だけでは上界がない");
    d.add_le({{0, 1}}, 2);
    require(d.solve({.want_bound = true}).objective_bound == 2., "独立した正確な行による上界");
}
void fractional_point_regression() {
    // 二進数で表せない頂点。等式の有理数解と、端点を変えると生じる矛盾を確認する
    for (int q : {3, 5, 7, 11, 29}) {
        LP p(2);
        p.add_eq({{0,static_cast<double>(q)}},1);
        p.add_eq({{0,1},{1,1}},1);
        p.maximize({{1,1}});
        for (int turn = 0; turn < 3; ++turn) {
            p.set_var_bounds(0,0,1);
            const auto r = p.solve({.want_bound=true});
            expect(r,1.-1./q);
            require(r.objective_bound && *r.objective_bound >= 1.-1./q-1e-14,
                    "有理数の実行可能点と最適境界");
            p.set_var_bounds(0,0,0);
            require(p.solve().status == Status::Infeasible, "固定端の変更による矛盾");
        }
    }
}

void cached_edits() {
    LP p(2);
    p.set_var_bounds(0, 0, 8);
    int cap = p.add_le(std::array{1, 1}, 5);
    p.maximize(std::array{2, 1});
    expect(p.solve({.want_bound=true}), 10);
    const LP::Options now{.time_limit_us=0, .want_bound=true};
    require(!p.set_rhs(cap, 5) && !p.set_row_bounds(cap, -LP::inf, 5), "上下限の同一設定");
    require(!p.set_objective_coefficient(0, 2), "目的係数の同一設定");
    p.set_var_bounds(0, 0, 8);
    require(!p.set_row_terms(cap, {{1, 1}, {0, 1}}), "並べ替えた同一行");
    p.maximize({{0, 1}, {1, 1}, {0, 1}}, 2);
    auto a = p.solve(now);
    expect(a, 12);
    require(a.objective_bound == 12., "同じ係数と新しい目的定数");
    p.add_le({{1, 1}}, 0);
    p.add_eq({{0, 1}}, 5);
    expect(p.solve(now), 12);
    require(p.set_rhs(cap, 3), "右辺の実変更");
    require(!p.solve(now).feasible, "実変更で旧結果を失効");
    require(p.solve().status == Status::Infeasible, "遅延した追加行を反映");

    // 目的だけを続けて変えたときと、その間に制約も変えたときを区別する
    LP edited(1);
    edited.set_var_bounds(0, 0, 5);
    const int limit = edited.add_le({{0, 1}}, 3);
    edited.maximize({{0, 1}});
    expect(edited.solve(), 3);
    edited.minimize({{0, -2}});
    edited.set_objective_coefficient(0, -3);
    require(edited.offer_solution(std::array{1.}), "目的変更後の候補検算");
    const auto repriced = edited.solve(now);
    require(repriced.feasible && repriced.feasible->objective == -9, "現在の目的で既存候補を採点");
    edited.maximize({{0, 2}});
    edited.set_rhs(limit, 1);
    edited.set_objective_coefficient(0, 4);
    require(edited.offer_solution(std::array{0.}), "制約変更後の候補検算");
    const auto checked = edited.solve(now);
    require(checked.feasible && checked.feasible->x[0] <= 1. && checked.feasible->objective <= 4.,
            "途中の制約変更を目的変更で取り消さない");
    expect(edited.solve(), 4);

    LP q(1);
    q.add_ge({{0, 1}}, 4);
    q.minimize({{0, 1}}, -2);
    expect(q.solve(), 2);
    q.add_le({{0, 1}}, 8);
    require(q.solve({.want_bound=true}).objective_bound == 2., "追加行を未構築の基底で下界を作る");
    q.set_objective_offset(3);
    require(q.solve(now).objective_bound == 7., "変更した定数を下界に反映");
    q.set_rhs(0, 6);
    expect(q.solve(), 9);
}

struct Half { int a, b, rhs; };
void random_vertices() {
    // 小整数の2変数多面体を頂点列挙。Cramerの分子・分母を整数のまま制約と目的で比較する
    std::mt19937 gen(20261203);
    auto draw = [&](int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(gen); };
    for (int seed = 0; seed < 200; ++seed) {
        LP p(2);
        p.set_var_bounds(0, -4, 4); p.set_var_bounds(1, -4, 4);
        std::vector<Half> rows{{1,0,4}, {-1,0,4}, {0,1,4}, {0,-1,4}};
        for (int i = 0; i < 5; ++i) {
            const Half h{draw(-4,4), draw(-4,4), draw(-5,10)};
            rows.push_back(h);
            p.add_le(std::array{h.a, h.b}, h.rhs);
        }
        for (int turn = 0; turn < 30; ++turn) {
            const int i = draw(0,4);
            Half& h = rows[4+i];
            if (turn % 5 == 0) {
                h.a = draw(-4,4); h.b = draw(-4,4);
                p.set_row_terms(i, std::array{h.a, h.b});
            } else if (turn % 5 == 1) {
                int lo = draw(-4,0), hi = draw(0,4);
                p.set_var_bounds(0, lo, hi);
                rows[0].rhs = hi; rows[1].rhs = -lo;
            } else {
                h.rhs = draw(-7,12); p.set_rhs(i, h.rhs);
            }
            const int ca = draw(-5,5), cb = draw(-5,5), off = draw(-6,6);
            const bool maximum = turn % 2 == 0;
            if (maximum) p.maximize(std::array{ca,cb}, off);
            else p.minimize(std::array{ca,cb}, off);
            int top = 0, denominator = 0;
            for (std::size_t j = 0; j < rows.size(); ++j) for (std::size_t k = 0; k < j; ++k) {
                auto [a,b,r] = rows[j]; auto [c,d,s] = rows[k];
                int det = a*d-c*b, x = r*d-s*b, y = a*s-c*r;
                if (det == 0) continue;
                if (det < 0) { det = -det; x = -x; y = -y; }
                if (std::ranges::any_of(rows, [&](Half t) { return t.a*x + t.b*y > t.rhs*det; })) continue;
                const int z = ca*x + cb*y + off*det;
                if (!denominator || (maximum ? z*denominator > top*det : z*denominator < top*det)) {
                    top = z; denominator = det;
                }
            }
            const auto result = p.solve({.want_bound = true});
            if (!denominator) {
                require(result.status == Status::Infeasible && !result.feasible, "頂点なし");
                continue;
            }
            expect(result, static_cast<double>(top)/denominator);
            for (Half t : rows)
                require(t.a*result.feasible->x[0] + t.b*result.feasible->x[1] <= t.rhs + 1e-7, "返却点の全制約");
            require(result.objective_bound.has_value(), "有界箱の証明");
            // fmaで b*分母-分子 の符号を検査。比較前に有理数をdoubleへ丸めない
            double diff = std::fma(*result.objective_bound, static_cast<double>(denominator), -static_cast<double>(top));
            require(maximum ? diff >= 0 : diff <= 0, "有理数最適値に対する厳密な境界");
        }
    }
}
void integer_pruning() {
    std::mt19937 gen(42);
    for (int seed = 0; seed < 20; ++seed) {
        constexpr int n = 8;
        std::array<int,n> profit{}, cost{}, weight{};
        LP p(n);
        for (int j = 0; j < n; ++j) {
            p.set_var_bounds(j, 0, 1);
            profit[j] = static_cast<int>(gen()%13) + 1;
            cost[j] = static_cast<int>(gen()%5) + 1;
            weight[j] = static_cast<int>(gen()%5) + 1;
        }
        p.add_le(cost, 10); p.add_le(weight, 12); p.maximize(profit);
        int exact = 0, best = 0;
        for (int mask = 0; mask < (1 << n); ++mask) {
            int gain = 0, a = 0, b = 0;
            for (int j = 0; j < n; ++j) if ((mask >> j) & 1) {
                gain += profit[j]; a += cost[j]; b += weight[j];
            }
            if (a <= 10 && b <= 12) exact = std::max(exact, gain);
        }
        auto search = [&](auto&& self, int j, int value) -> void {
            const auto r = p.solve({.want_bound = true});
            if (r.status == Status::Infeasible) return;
            require(r.status == Status::Optimal, "整数探索の緩和");
            if (r.objective_bound && *r.objective_bound <= best) return;
            if (j == n) { best = std::max(best, value); return; }
            p.set_var_bounds(j, 1, 1); self(self, j+1, value+profit[j]);
            p.set_var_bounds(j, 0, 0); self(self, j+1, value);
            p.set_var_bounds(j, 0, 1);
        };
        search(search, 0, 0);
        require(best == exact, "枝刈り後の整数スコア");
    }
}

void seed_models() {
    // 有限端点・片側無限・符号が逆の行を混ぜ、既知の最適値と照合する
    constexpr int size = 128;
    LP cover(size);
    std::vector<int> cost(size, 1);
    for (int j = 0; j < size; ++j) {
        if (j % 2 == 0) {
            cover.set_var_bounds(j, 0, j % 4 == 0 ? LP::inf : 4.);
            cover.add_ge({{j, 1.}}, 2.);
        } else {
            cover.set_var_bounds(j, j % 4 == 1 ? -LP::inf : -4., 0);
            cover.add_le({{j, 1.}}, -2.);
            cost[j] = -1;
        }
    }
    cover.minimize(cost);
    expect(cover.solve(), 2. * size);
    cover.add_le({{0, 1.}}, 1.);
    require(cover.solve().status == Status::Infeasible, "被覆の境界を矛盾させる");

    // 密な符号混在行で、初期候補生成後の最適値と固定変数の変更を確認する
    LP dense(size);
    std::vector<int> row(size), profit(size);
    for (int j = 0; j < size; ++j) {
        dense.set_var_bounds(j, 0, 1);
        row[j] = j % 2 == 0 ? 1 : -1;
        profit[j] = size - j;
    }
    for (int i = 0; i < 48; ++i) dense.add_row(row, -1., 0.);
    dense.maximize(profit);
    expect(dense.solve(), size * (size + 1.) / 2.);
    dense.set_var_bounds(0, 0., 0.);
    expect(dense.solve(), size * (size + 1.) / 2. - profit[0]);
}

void regression_models() {
    // 自由変数または有限区間の変数に、既知の観測を2個ずつ置く。目的は絶対誤差の和または最大値
    std::mt19937 rng(5361);
    constexpr int groups = 40;
    for (bool maximum_error : {false, true}) for (bool bounded : {false, true}) {
        LP p(groups);
        for (int j = 0; j < groups; ++j)
            p.set_var_bounds(j, bounded ? -10.0 : -LP::inf, bounded ? 10.0 : LP::inf);
        const int common = maximum_error ? p.add_var(0, LP::inf) : -1;
        std::vector<LP::Term> objective;
        if (maximum_error) objective.push_back({common, -1});
        double expected = 0;
        for (int j = 0; j < groups; ++j) {
            const int center = static_cast<int>(rng() % 9) - 4;
            const int radius = static_cast<int>(rng() % 4) + 1;
            const double scale = std::ldexp(1.0, static_cast<int>(rng() % 7) - 3);
            // 二つの観測の中点で両者の誤差は radius。行の尺度と符号を変えても最適値は同じ
            for (int observed : {center - radius, center + radius}) {
                const int slack = maximum_error ? common : p.add_var(0, LP::inf);
                if (!maximum_error) objective.push_back({slack, 1});
                p.add_le({{j, scale}, {slack, -scale}}, scale * observed);
                p.add_le({{j, -scale}, {slack, -scale}}, -scale * observed);
            }
            expected = maximum_error ? std::max(expected, static_cast<double>(radius)) : expected + 2 * radius;
        }
        if (maximum_error) p.maximize(objective);
        else p.minimize(objective);
        expect(p.solve(), maximum_error ? -expected : expected);
    }
}

void tightened_optimum() {
    LP p(3);
    for (int j = 0; j < 3; ++j) p.set_var_bounds(j, 0, 4);
    p.add_le({{0, 1}, {1, 1}}, 4);
    p.maximize({{0, 3}, {1, 1}, {2, -2}});
    expect(p.solve(), 12);
    // 縮小で最適点が残る場合は、追加の探索時間がなくても最適と返せる
    p.set_var_bounds(1, 0, 0);
    p.set_var_bounds(0, 3, 4);
    expect(p.solve({.time_limit_us = 0}), 12);
    // 最適点を外す縮小、固定解除、係数変更の後は、最新のモデルで改めて最適性を確かめる
    p.set_var_bounds(0, 3, 3);
    require(p.solve({.time_limit_us = 0}).status == Status::TimeLimit, "最適点を除いた縮小");
    expect(p.solve(), 9);
    p.set_var_bounds(1, 0, 4);
    expect(p.solve({.want_bound = true}), 10);
    p.set_objective_coefficient(1, -1);
    expect(p.solve(), 9);
}

void box_optimality() {
    LP p(2);
    p.set_var_bounds(0, -1, 1);
    p.set_var_bounds(1, -LP::inf, LP::inf);
    p.add_row({{0, 1}, {1, 1}}, -2, 3);
    p.maximize({{0, 1}}, 4);
    // 許容誤差内の持ち込み解よりも、元の上下限で最適性を確かめた点を返す
    require(p.offer_solution(std::array{1.0 + 1e-9, 0.0}), "持ち込み解の許容差");
    const auto r = p.solve({.want_bound = true});
    expect(r, 5);
    require(r.feasible->x[0] == 1 && r.objective_bound == 5, "端点の解と境界");
    p.minimize({{0, 3}});
    expect(p.solve(), -3);
    p.add_ge({{0, 1}}, 0);
    expect(p.solve(), 0);

    // 行係数の桁が変わる場合にも、辞書用の上下限を元の行と同時に更新する
    LP units(1);
    const double factor = std::ldexp(1., 24);
    const int row = units.add_le({{0, factor}}, 2 * factor);
    units.maximize({{0, 1}});
    expect(units.solve(), 2);
    units.set_rhs(row, 3 * factor);
    expect(units.solve(), 3);
    units.set_row_terms(row, {{0, 1. / factor}});
    units.set_rhs(row, 4. / factor);
    expect(units.solve(), 4);
    require(units.solve({.want_bound=true}).objective_bound == 4., "行倍率更新後の保証境界");

    // 辞書を構築した後の変数追加で、古い辞書の重みを参照しない
    LP rebuilt(1);
    const int cap = rebuilt.add_le({{0, 1}}, 2);
    rebuilt.maximize({{0, 1}});
    expect(rebuilt.solve(), 2);
    rebuilt.add_var(0, 1);
    rebuilt.set_var_bounds(0, 0, 2);
    expect(rebuilt.solve(), 2);
    require(rebuilt.solve({.want_bound = true}).objective_bound == 2, "変数追加後の境界");
    rebuilt.set_rhs(cap, 1);
    expect(rebuilt.solve(), 1);
}

void numerical_regressions() {
    // 行列・変数の並びを替えても、同時にしか動けない変数の微小な利益を拾う
    std::mt19937 rng(1957);
    for (int trial = 0; trial < 120; ++trial) {
        LP p(4);
        std::array<int, 4> ids{0, 1, 2, 3};
        std::shuffle(ids.begin(), ids.end(), rng);
        std::array<double, 4> cost{};
        const double big = trial % 3 == 0 ? 1. : std::ldexp(1., 70);
        const double gain = trial % 3 == 0 ? 1e-12 : 1.;
        cost[ids[0]] = big; cost[ids[1]] = -big; cost[ids[2]] = gain;
        p.maximize(cost);
        if (trial % 2) p.set_var_bounds(ids[3], 0, 1024);
        std::shuffle(ids.begin(), ids.end(), rng);
        std::vector<std::array<int, 4>> rows;
        for (int j = 1; j < 4; ++j) {
            std::array<int, 4> row{};
            row[ids[j]] = 1; row[ids[j-1]] = -1; rows.push_back(row);
            for (int& a : row) a = -a;
            rows.push_back(row);
        }
        std::shuffle(rows.begin(), rows.end(), rng);
        for (auto row : rows) p.add_le(row, 0);
        const auto r = p.solve({.want_bound=true});
        if (trial % 2)
            require(r.status == Status::Optimal && r.feasible && r.feasible->objective == 1024 * gain, "連動変数の最適値");
        else require(r.status == Status::Unbounded && r.feasible && !r.objective_bound, "連動変数の非有界性");
    }

    // 元の行活動量と定数込みの目的値は、大きな項が打ち消し合っても検算できる
    const double scale = std::ldexp(1., 80);
    LP cancel(3);
    cancel.add_eq(std::array{1, 1, -1}, 0);
    require(!cancel.offer_solution(std::array{scale, 1., scale}), "行活動量の相殺");
    cancel.set_rhs(0, 1);
    require(cancel.offer_solution(std::array{scale, 1., scale}), "相殺後に等式を満たす点");
    LP off(2);
    off.set_var_bounds(0, scale, scale); off.set_var_bounds(1, 1, 1);
    off.maximize(std::array{1, 1}); off.solve();
    off.set_objective_offset(-scale);
    expect(off.solve({.time_limit_us=0}), 1);

    // doubleの最大値付近で符号の違う2項を加算する。正しい保証境界は隣の表現可能値
    const double largest = std::numeric_limits<double>::max();
    const double small = std::ldexp(3., 970);
    for (bool maximum : {false, true}) for (bool reverse : {false, true}) {
        LP p(2);
        p.set_var_bounds(0, 1, 1); p.set_var_bounds(1, 1, 1);
        std::array<double, 2> c{small, -largest};
        if (reverse) std::swap(c[0], c[1]);
        if (maximum) p.maximize(c);
        else { for (double& a : c) a = -a; p.minimize(c); }
        const auto r = p.solve({.want_bound=true});
        const double upper = std::nextafter(std::nextafter(-largest, 0.), 0.);
        require(r.status == Status::Optimal && r.objective_bound == (maximum ? upper : -upper),
                "極端な有限値でも安全側に丸めた目的境界");
    }

    // 自由変数の原点は許容差内だが、x>=d, y>=d と x+y<=d は両立しない
    LP contradiction;
    contradiction.add_var(-LP::inf, LP::inf);
    contradiction.add_var(-LP::inf, LP::inf);
    contradiction.add_var();
    const double delta = 0x1p-36;
    contradiction.add_ge({{0, 1}}, delta);
    contradiction.add_ge({{1, 1}}, delta);
    contradiction.add_le({{0, 1}, {1, 1}}, delta);
    contradiction.maximize({{2, 1}});
    const auto uncertain = contradiction.solve();
    require(uncertain.status == Status::NumericalFailure || uncertain.status == Status::Infeasible,
            "出発可能な点のない非有界方向");

    // 1/3 はdoubleで厳密に書けないが、3x=1 の実行可能性は分子・分母で確認できる
    LP fraction(2);
    fraction.add_eq({{0, 3}}, 1);
    fraction.maximize({{1, 1}});
    const auto unbounded = fraction.solve();
    require(unbounded.status == Status::Unbounded && unbounded.feasible &&
            unbounded.feasible->x[0] == 1./3, "共通分母による非有界出発点");
    // ごく小さい矛盾も証明できる場合は、有限最適や非有界と区別する
    for (bool unbounded_var : {false, true}) {
        LP p(2);
        if (unbounded_var) p.maximize({{1, 1}});
        int row = p.add_ge({}, 1e-12);
        require(p.solve().status == Status::Infeasible && !p.offer_solution(std::array{0., 0.}), "空行の微小な矛盾");
        p.set_row_terms(row, {{0, 1}}); p.set_rhs(row, 1. + 1e-12); p.add_le({{0, 1}}, 1.);
        const auto r = p.solve();
        require(r.status == Status::Infeasible || r.status == Status::NumericalFailure, "許容差内の行の矛盾");
    }

    // 丸めのあった係数を個別に上書きする。残った別の係数の丸めは引き続き区別する
    LP p(2);
    for (int j = 0; j < 2; ++j) p.set_var_bounds(j, 0, 1);
    const double tiny = std::ldexp(1., -60);
    p.maximize({{0, 1}, {0, tiny}, {1, 1}, {1, tiny}});
    p.set_objective_coefficient(0, 1);
    require(!p.solve({.want_bound=true}).objective_bound, "未変更の丸めを残す");
    p.set_objective_coefficient(1, 1);
    require(p.solve({.want_bound=true}).objective_bound == 2., "最後の上書きで境界を回復");
}

void repeated_terms() {
    // 入力の並びで部分和が丸められても、本来の制約 x <= 1 と本来の目的 x が残る
    const double large = 0x1p53;
    const std::array<LP::Term, 5> data{{{0,large},{1,0},{0,1},{0,-large},{-1,0}}};
    const auto terms = data | std::views::take_while([](LP::Term t) { return t.var >= 0; });
    static_assert(!std::ranges::common_range<decltype(terms)>);
    LP p(2);
    p.set_var_bounds(0,0,2);
    p.set_var_bounds(1,0,0);
    const int row = p.add_le(terms,1);
    p.maximize(terms);
    const auto r = p.solve({.want_bound=true});
    expect(r,1);
    require(r.feasible->x[0] == 1 && r.objective_bound == 1, "重複する行と目的の係数");
    p.set_row_terms(row, {{0,large},{0,1},{0,-large},{0,-1}});
    expect(p.solve(),2);

    // 残差が複数段にわたる場合と、ちょうど中点の両側にある場合を区別する
    LP fixed(1);
    fixed.set_var_bounds(0,1,1);
    const double half = 0x1p-53, tiny = 0x1p-110;
    fixed.minimize({{0,large},{0,1},{0,half},{0,tiny},{0,-large},{0,-1},{0,-half}});
    const auto exact = fixed.solve({.want_bound=true});
    require(exact.status == Status::Optimal && exact.feasible && exact.feasible->objective == tiny &&
            exact.objective_bound == tiny, "残差が最後に厳密な係数になる");
    for (double sign : {-1., 1.}) {
        fixed.maximize({{0,1},{0,half},{0,sign*tiny}});
        const auto rounded = fixed.solve({.want_bound=true});
        const double expected = sign < 0 ? 1 : std::nextafter(1.,2.);
        require(rounded.feasible && rounded.feasible->objective == expected && !rounded.objective_bound,
                "中点の両側の正しい丸めと未保証の区別");
    }
}

void tightened_rows() {
    const LP::Options now{.time_limit_us=0, .want_bound=true};
    for (int sign : {-1, 1}) {
        LP p(2);
        p.set_var_bounds(0,0,4);
        p.set_var_bounds(1,0,4);
        p.add_le({{0,1},{1,1}},3);
        const int row = p.add_row({{0,2},{1,-1}},-5,9);
        if (sign > 0) p.maximize({{0,2},{1,1}},1);
        else p.minimize({{0,-2},{1,-1}},-1);
        expect(p.solve({.want_bound=true}),sign*7);
        // 最適点(3,0)と目的境界を保持する。最適点を残す追加行を挟んでも使える
        p.set_row_bounds(row,-1,7);
        p.add_ge({{0,1}},1);
        p.set_row_bounds(row,0,6);
        const auto same=p.solve(now);
        expect(same,sign*7);
        require(same.objective_bound == sign*7 && same.feasible->x == std::vector<double>({3,0}),
                "両側行の縮小後の最適点");
        // 許容差内でも元の点が新しい上限を超えれば再確認する
        p.set_row_bounds(row,0,std::nextafter(6.,0.));
        require(p.solve(now).status == Status::TimeLimit, "行の微小違反で最適性を失効");
        p.set_row_bounds(row,-1,3);
        expect(p.solve(),sign*6);
        p.set_row_bounds(row,-5,9);
        require(p.solve(now).status == Status::TimeLimit, "行の拡張では再最適化");
        expect(p.solve(),sign*7);
    }
    // 未検証の点は最適状態を持ち越さない。等式3x=1の最適点はdoubleでは厳密に表現できない
    LP fraction(1);
    fraction.add_eq({{0,3}},1);
    const int cap=fraction.add_le({{0,1}},2);
    fraction.maximize({{0,1}});
    expect(fraction.solve(),1./3);
    fraction.set_rhs(cap,1);
    require(fraction.solve(now).status == Status::TimeLimit,"別の行での丸めを見逃さない");
    expect(fraction.solve(),1./3);
}

void continuation() {
    LP p(85);
    std::mt19937 gen(17);
    std::vector<double> a(85);
    for (int i = 0; i < 180; ++i) {
        for (double& x : a) x = static_cast<double>(gen() % 9);
        p.add_le(a, 55. + i % 8);
    }
    for (int j = 0; j < 85; ++j) p.set_var_bounds(j, 0, 4);
    for (double& x : a) x = 1. + static_cast<double>(gen() % 7);
    p.maximize(a);
    LP fresh = p;
    require(p.offer_solution(std::vector<double>(85)), "時間分割用の初期点");
    const auto exact = fresh.solve({.want_bound = true});
    require(exact.status == Status::Optimal, "一括求解");
    for (int k = 0; k < 20000; ++k) {
        auto result = p.solve({.time_limit_us = 100, .want_bound = true});
        require(result.feasible.has_value(), "途中の候補");
        if (result.objective_bound)
            require(*result.objective_bound + 1e-8 >= exact.feasible->objective, "途中の上界");
        if (result.status == Status::Optimal) { expect(result, exact.feasible->objective); return; }
        require(result.status == Status::TimeLimit, "再開前の状態");
    }
    require(false, "時間分割で終了");
}
} // namespace
int main() {
    debug_output();
    public_api();
    certified_results();
    fractional_point_regression();
    cached_edits();
    random_vertices();
    integer_pruning();
    seed_models();
    regression_models();
    tightened_optimum();
    tightened_rows();
    box_optimality();
    numerical_regressions();
    repeated_terms();
    continuation();
    std::cout << "OK: public API, 6000 exact-vertex comparisons, integer pruning, timed continuation\n";
}
#endif
