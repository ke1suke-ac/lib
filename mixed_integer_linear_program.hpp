#pragma once
// 混合整数線形計画。二値・一般整数を分枝し、連続配分をLPで最適化する。局所求解と中断再開に対応
// 整数の有限端・指定値は絶対値2^53以下。浮動小数点とソフト締切の契約は同梱LPに従う
// Optimal はLPの数値精度での解決。objective_bound は別に検証した境界。時間切れの feasible は空の場合もある
// 整数モデルは無編集なら探索を継続。域・行・目的係数を編集すると木を作り直し、前回解を再検算する
// 目的定数のみの編集と、正規化して同一と確認できる再設定は木を保持する
// 固定で域が変わらなければ親の探索を続ける。域を狭めた局所解は元モデルで検査し、全整数固定の反復では直前の局所LP基底を再利用する
#include <bits/stdc++.h>
#include "linear_program_v14.hpp"

namespace mixed_integer_linear_programming {

class MixedIntegerLinearProgram {
    using LP = linear_programming::LinearProgram;
    using Box = LP::Box;
    using List = std::initializer_list<LP::Term>;
public:
    using Term = LP::Term;
    using Clock = LP::Clock;
    using Options = LP::Options;
    using Status = LP::Status;
    using Solution = LP::Solution;
    using Result = LP::Result;
    static constexpr double inf = LP::inf;
    struct Fix { int var; std::int64_t value; };

private:
    static constexpr std::int64_t limit = 1LL << 53;
    LP model_;
    struct Variable { char kind = 0; bool empty = false; }; // 0は連続、1は一般整数、2は二値
    std::vector<Variable> variables_;
    std::vector<int> integers_;
    int empty_ = 0;
    // visitは子の処理、falseは親の域を戻す操作
    struct Move { int var; Box box; double bound; bool visit; };
    struct Search {
        LP lp;
        LP::Certificate certificate; // この木で変数域を変える間だけ、行の寄与を再利用する
        std::vector<Move> moves;
        double bound = inf, closed = -inf;
        bool lattice = false;
        bool at_root = true, unresolved = false;
        explicit Search(LP model) : lp(std::move(model)) { lp.set_objective_offset(0); }
        void close(double upper, bool uncertain = false) {
            closed = std::max(closed, upper);
            unresolved |= uncertain;
        }
    };
    std::optional<Search> search_;
    std::optional<LP> fixed_basis_; // 全整数固定に使ったLP。元モデルの編集で破棄する
    struct Point { std::vector<double> x; LP::Sum price; };
    // 厳密に検証できた達成点と、それより高得点だが許容差を使った候補を別々に保持する
    std::optional<Point> witness_, candidate_;
    // 最大化向き・目的定数を除いた値。safe_は実現できる下界、bound_は全域の上界
    double safe_ = -inf, bound_ = inf;
    Status status_ = Status::TimeLimit;
    bool dirty_ = false;

    bool within_bound(LP::Sum price) const {
        // 返却候補の順位だけに元LPの許容差を使う。枝刈りはsafe_とbound_を直接比較する
        return LP::fits(model_.sense_ * price.value(), {-inf, bound_});
    }
    const Point* best() const {
        if (candidate_ && (!witness_ || (status_ != Status::Unbounded &&
            within_bound(candidate_->price) && model_.better(candidate_->price, witness_->price)))) return &*candidate_;
        return witness_ ? &*witness_ : nullptr;
    }
    void reset() {
        fixed_basis_.reset();
        search_.reset();
        status_ = Status::TimeLimit;
        bound_ = inf;
        safe_ = -inf;
        dirty_ = true;
    }
    // 実行可能性と目的を外向きに検算し、枝刈りに使える達成値を求める
    double certified(std::span<const double> x) const {
        if (!model_.exact_cost() || !model_.contains_point(x)) return -inf;
        // 改善向きの目的を下側へ丸めるため、符号を反転して上側の積和を取る
        double upper = 0;
        for (int j = 0; j < model_.n(); ++j)
            upper = LP::add_up(upper, LP::mul_up(-model_.sense_ * model_.cost_[j], x[j]));
        return -upper;
    }
    bool evaluate(std::span<const double> x, LP::Sum& value) const {
        if (std::ssize(x) != model_.n() || empty_) return false;
        for (int j : integers_)
            if (x[j] != std::trunc(x[j]) || x[j] < model_.vars_[j].lo || x[j] > model_.vars_[j].hi ||
                std::abs(x[j]) > limit) return false;
        return model_.evaluate(x, value);
    }
    static void save(std::optional<Point>& slot, std::span<const double> x, LP::Sum price) {
        if (!slot) slot.emplace();
        slot->x.assign(x.begin(), x.end());
        slot->price = price;
    }
    bool confirm_ray(std::span<const double> x, bool integers_fixed) {
        if (!witness_) {
            LP::Sum value;
            // 固定葉ではLPが有理数の出発点まで証明済み。それ以外は丸めた整数案を元モデルで確認
            if (!evaluate(x, value) || (!integers_fixed && !model_.contains_point(x))) return false;
            save(witness_, x, value);
        }
        status_ = Status::Unbounded;
        return true;
    }
    bool accept(std::span<const double> x) {
        LP::Sum value;
        if (!evaluate(x, value)) return false;
        // 非有界の改善方向を証明済みなら、その出発点を保つ
        if (status_ == Status::Unbounded) return true;
        if (model_.sense_ * value.value() > safe_) {
            const double achieved = certified(x);
            if (std::isfinite(achieved)) {
                // 証明値の丸めと実際の得点は別々に比較し、より良い提出点を保つ
                safe_ = std::max(safe_, achieved);
                if (!witness_ || model_.better(value, witness_->price)) save(witness_, x, value);
                return true;
            }
        }
        // 保証境界を明らかに超す許容差内の点より、境界と両立する候補を優先する
        if (witness_ && (!model_.better(value, witness_->price) || !within_bound(value))) return true;
        if (candidate_) {
            const bool inside = within_bound(value), old_inside = within_bound(candidate_->price);
            if (inside != old_inside ? !inside : !model_.better(value, candidate_->price)) return true;
        }
        save(candidate_, x, value);
        return true;
    }
    void refresh() {
        if (!dirty_) return;
        dirty_ = false;
        auto witness = std::exchange(witness_, std::nullopt);
        auto candidate = std::exchange(candidate_, std::nullopt);
        if (witness) accept(witness->x);
        if (candidate) accept(candidate->x);
    }
    Result result(bool want) const {
        Result out{empty_ ? Status::Infeasible : status_, std::nullopt, std::nullopt};
        if (empty_ || dirty_) return out;
        if (const Point* point = best()) {
            out.feasible.emplace(point->x, point->price.value(model_.offset_));
            if (out.status == Status::Optimal && candidate_ &&
                !within_bound(candidate_->price) && !LP::fits(safe_, {bound_,inf})) out.status = Status::NumericalFailure;
        }
        if (want && status_ != Status::Infeasible && status_ != Status::Unbounded)
            out.objective_bound = model_.display_bound(bound_);
        return out;
    }
    // 未処理の兄弟に移る。通り過ぎた枝の域を戻し、保証境界だけで枝を省く
    bool advance(Search& s) {
        s.at_root = false;
        while (!s.moves.empty()) {
            const auto move = s.moves.back();
            s.moves.pop_back();
            if (move.visit && move.bound <= safe_) {
                s.close(move.bound);
                continue;
            }
            s.lp.set_var_bounds(move.var, move.box.lo, move.box.hi);
            if (move.visit) {
                // 子は既存基底から解く。整数解があれば再検査待ちのLP候補の修復も省ける
                s.lp.seed_tried_ = true;
                if (witness_ && s.lp.candidate_ == LP::Candidate::CheckConstraints)
                    s.lp.candidate_ = LP::Candidate::None;
                s.bound = move.bound;
                return true;
            }
        }
        bound_ = std::min(bound_, s.closed);
        const bool feasible = witness_ || candidate_;
        status_ = (s.unresolved || (feasible && s.closed == -inf))
            ? Status::NumericalFailure : (feasible ? Status::Optimal : Status::Infeasible);
        return false;
    }
    void add_cliques(LP& lp, Clock::time_point end) const {
        // 2*j は x[j]=0、2*j+1 は x[j]=1。互いに両立しない選択を小さいIDから記録する
        std::vector<std::vector<int>> conflicts;
        auto binary = [&](int j) { return variables_[j].kind && lp.vars_[j] == Box{0,1}; };
        if (std::ranges::none_of(integers_, binary)) return;
        for (const auto& row : model_.rows_) {
            if (!row.exact || row.terms.size() != 2) continue;
            const auto a = row.terms[0], b = row.terms[1];
            if (!binary(a.var) || !binary(b.var)) continue;
            // 上下の各制約について、左辺が最も厳しくなる二値の組を調べる
            for (double dir : {-1., 1.}) {
                const double x = dir * a.coef, y = dir * b.coef;
                if (std::max(0., x) + std::max(0., y) <= dir * row.box.endpoint(dir)) continue;
                if (conflicts.empty()) conflicts.resize(2 * lp.n());
                conflicts[2*a.var + (x > 0)].push_back(2*b.var + (y > 0));
            }
        }
        for (auto& list : conflicts) std::ranges::sort(list);
        for (int start = 0; start < std::ssize(conflicts); ++start) {
            if (conflicts[start].size() < 2) continue;
            if (LP::expired(end)) break;
            // 加えた全ての選択と競合するものだけを残し、集合全体から高々一つに絞る
            std::vector<int> clique{start};
            for (int j : conflicts[start]) {
                if (LP::expired(end)) return;
                // j は start の競合リストから取ったので、追加済みの他の要素だけを確認する
                if (std::all_of(clique.begin() + 1, clique.end(), [&](int k) { return std::ranges::binary_search(conflicts[k], j); }))
                    clique.push_back(j);
            }
            if (clique.size() < 3) continue;
            std::vector<Term> terms;
            int rhs = 1;
            for (int j : clique) {
                const bool one = j % 2 != 0;
                terms.push_back({j/2, one ? 1. : -1.});
                rhs -= !one;
            }
            lp.add_le(terms, rhs);
        }
    }
    void explore(Search& s, Clock::time_point end) {
        // 各節点は同じ辞書を使い、締切に達したLPは次回の呼出までそのまま保持する
        while (!LP::expired(end)) {
            if (!s.at_root && s.lp.bound_stage_ == 0 && s.lp.prepared_ && !s.lp.phase_ && !s.lp.prices_dirty_) {
                // 前の基底の双対重みも子の域で検算できる。更新の余地がなければLPを解かずに閉じる
                s.lp.tighten_bound(s.lp.h(), &s.certificate);
                // 域を狭めても最適基底を引き継げた節点では、これで終了時の境界検算も済む
                s.lp.bound_stage_ = s.lp.status_ == Status::Optimal ? 2 : 1;
                const double bound = s.lattice ? std::floor(s.lp.bound_) : s.lp.bound_;
                s.bound = std::min(s.bound, bound);
                if (s.bound <= safe_) {
                    s.close(s.bound);
                    if (!advance(s)) return;
                    continue;
                }
            }
            auto r = s.lp.solve_impl({.deadline=end, .want_bound=true}, &s.certificate);
            if (r.objective_bound) s.bound = std::min(s.bound, model_.sense_ * *r.objective_bound);
            if (s.lattice) s.bound = std::floor(s.bound);
            if (s.at_root) bound_ = s.bound;
            int split = -1, free_var = -1;
            double largest_fraction = 0, value = 0;
            bool integral = false;
            if (r.feasible) {
                auto& x = r.feasible->x;
                // 端数が0.5に近い自由変数を選び、先に近い方の整数を調べる
                for (int j : integers_) {
                    const Box box = s.lp.vars_[j];
                    if (box.lo == box.hi) {
                        x[j] = box.lo;
                        continue;
                    }
                    if (free_var < 0) free_var = j;
                    const double real = std::clamp(x[j], box.lo, box.hi);
                    x[j] = std::round(real);
                    const double distance = std::abs(real - x[j]);
                    if (distance > largest_fraction) {
                        split = j;
                        largest_fraction = distance;
                        value = real;
                    }
                }
                // LPの検証済み方向は有理数なので、適当な整数倍を取れば離散成分も整数で進める
                const bool has_ray = r.status == Status::Unbounded;
                if (has_ray && confirm_ray(x, free_var < 0)) return;
                bool valid = accept(x);
                // 連続座標の丸め直しも元モデルで全行を検査し、保証可能な達成値を拾う
                if (integers_.size() != x.size()) {
                    bool changed = false;
                    for (double& v : x) {
                        const double near = std::round(v);
                        if (near != v && std::abs(near - v) < 1e-8) {
                            v = near;
                            changed = true;
                        }
                    }
                    if (changed) {
                        if (has_ray && confirm_ray(x, false)) return;
                        valid = accept(x) || valid;
                    }
                }
                integral = split < 0 && valid;
                if (integral && free_var >= 0) {
                    split = free_var;
                    value = x[split];
                }
            }
            if (r.status == Status::TimeLimit) return;
            // 未解決の数値問題を不可能とみなさず、他の兄弟は最後まで調べる
            if (r.status != Status::Infeasible) {
                if (s.bound <= safe_ || (r.status == Status::Optimal && integral && free_var < 0)) {
                    s.close(s.bound);
                } else if (split >= 0 && std::abs(value) <= limit) {
                    // 根の緩和解が整数域の端にある変数を仮固定し、残る端数から調べる
                    if (!integral && s.at_root && r.status == Status::Optimal) {
                        for (int j : integers_) {
                            const Box box = s.lp.vars_[j];
                            if (j == split || box.lo == box.hi) continue;
                            const double v = s.lp.best_x_[j];
                            double first;
                            Box rest = box;
                            if (std::abs(v - box.lo) <= 1e-8 && std::abs(box.lo) < limit) {
                                first = box.lo;
                                ++rest.lo;
                            } else if (std::abs(v - box.hi) <= 1e-8 && std::abs(box.hi) < limit) {
                                first = box.hi;
                                --rest.hi;
                            } else continue;
                            s.moves.push_back({j, box, s.bound, false});
                            s.moves.push_back({j, rest, s.bound, true});
                            s.lp.set_var_bounds(j, first, first);
                        }
                    }
                    // LP値に最も近い整数をまず固定し、下側・上側に残る範囲もスタックに保持する
                    const int j = split;
                    const Box old = s.lp.vars_[j];
                    const double lo = std::floor(value);
                    const double k = lo + (value - lo > 0.5);
                    s.moves.push_back({j,old,s.bound,false});
                    if ((k==limit && old.hi>k) || (k==-limit && old.lo<k)) {
                        s.close(s.bound, true);
                    }
                    if (k<old.hi && k<limit) s.moves.push_back({j,{k+1,old.hi},s.bound,true});
                    if (old.lo<k && -limit<k) s.moves.push_back({j,{old.lo,k-1},s.bound,true});
                    s.moves.push_back({j,{k,k},s.bound,true});
                } else {
                    s.close(s.bound, true);
                }
            }
            if (!advance(s)) return;
        }
    }
    Result solve_impl(Options opt, std::optional<LP>* basis) {
        if (integers_.empty()) return model_.solve(opt);
        const auto end = LP::deadline(opt);
        if (empty_ || status_ != Status::TimeLimit || LP::expired(end)) return result(opt.want_bound);
        refresh();
        if (!search_) {
            // ゼロに近い端点が合法なら最初のLPを解く前から提出できる
            std::vector<double> x(model_.n());
            for (int j = 0; j < model_.n(); ++j)
                x[j] = std::clamp(0., model_.vars_[j].lo, model_.vars_[j].hi);
            accept(x);
            // 目的が一定か全変数が固定なら、厳密に実行可能な点を一つ検証した時点で最適
            if ((safe_ == 0 && std::ranges::all_of(model_.cost_, [](double c) { return c == 0; })) ||
                (std::isfinite(safe_) && std::ranges::all_of(model_.vars_, [](Box b) { return b.lo == b.hi; }))) {
                bound_ = model_.upper(0);
                status_ = Status::Optimal;
                return result(opt.want_bound);
            }
            // 全整数固定では制約行と連続域が共通。前回の基底の整数域を今回の値に合わせる
            if (basis && *basis) {
                search_.emplace(std::move(**basis));
                for (int j : integers_) {
                    const Box b = model_.vars_[j];
                    search_->lp.set_var_bounds(j, b.lo, b.hi);
                }
            } else search_.emplace(model_);
            if (!basis) add_cliques(search_->lp, end);
            // 整数係数の離散変数だけが目的に寄与するなら、目的定数を除いた値は整数
            search_->lattice = model_.exact_cost();
            for (int j = 0; j < model_.n(); ++j) {
                const double c = model_.cost_[j];
                if (c != 0 && (!variables_[j].kind || std::trunc(c) != c)) {
                    search_->lattice = false;
                    break;
                }
            }
        }
        explore(*search_,end);
        if (basis) {
            // 数値回復を使い切った基底は捨て、次回は元モデルから始める
            if (search_->lp.status_ == Status::NumericalFailure || status_ == Status::NumericalFailure) basis->reset();
            else *basis = std::move(search_->lp);
        }
        if (status_ != Status::TimeLimit) search_.reset();
        return result(opt.want_bound);
    }
    // 固定後の変数域で、一行の制約を許容差込みでも満たせないかを検査する
    static bool excludes_box(const LP::Row& row, std::span<const Box> box) {
        if (!row.exact) return false;
        for (double sign : {-1., 1.}) {
            const double required = sign * row.box.endpoint(-sign);
            if (!std::isfinite(required)) continue;
            // 各項がとり得る最大値を足し、矛盾しそうな側だけを再検算する
            double estimate = 0;
            for (auto t : row.terms) {
                const double c = sign * t.coef;
                estimate += c * box[t.var].endpoint(c);
            }
            if (!(estimate < required)) continue;
            // 上向き丸めでも下限に届かないことを確かめてから打ち切る
            double upper = 0;
            for (auto t : row.terms)
                upper = LP::add_up(upper, LP::support(sign * t.coef, box[t.var]));
            if (upper < required && !LP::fits(upper, {required, inf})) return true;
        }
        return false;
    }
    // 整数条件と交差した域を返す。空の場合はloがhiより大きい
    static Box domain(char kind, double lo, double hi) {
        LP::valid_box(lo, hi);
        if (!kind) return {lo, hi};
        assert((!std::isfinite(lo) || std::abs(lo) <= limit) && (!std::isfinite(hi) || std::abs(hi) <= limit));
        lo = std::ceil(lo);
        hi = std::floor(hi);
        return kind == 2 ? Box{std::max(0., lo), std::min(1., hi)} : Box{lo, hi};
    }
    int add(double lo, double hi, char kind) {
        const Box b = domain(kind, lo, hi);
        const bool empty = b.lo > b.hi;
        const int j = model_.add_var(empty ? 0 : b.lo, empty ? 0 : b.hi);
        variables_.push_back({kind, empty});
        if (kind) integers_.push_back(j);
        empty_ += empty;
        reset();
        return j;
    }
public:
    // 非負連続変数をn個持つ空モデルを作る O(n)
    explicit MixedIntegerLinearProgram(int n=0) : model_(n), variables_(n) {}
    // 連続変数を追加してIDを返す 償却O(1)、編集中の探索状態破棄を除く
    int add_var(double lo=0, double hi=inf) { return add(lo,hi,0); }
    // 一般整数変数を追加してIDを返す 償却O(1)、探索状態破棄を除く
    int add_integer(double lo=0, double hi=inf) { return add(lo,hi,1); }
    // 二値変数を追加してIDを返す 償却O(1)、探索状態破棄を除く
    int add_binary() { return add(0,1,2); }
    // 両側制約を追加する 密O(n)、疎O(k log k)以下、以降の編集も探索の破棄費用を除く
    template<class R=List> int add_row(const R& t, double lo, double hi) { reset(); return model_.add_row(t,lo,hi); }
    // 上限制約を追加する 密O(n)、疎O(k log k)以下
    template<class R=List> int add_le(const R& t, double rhs) { return add_row(t,-inf,rhs); }
    // 下限制約を追加する 密O(n)、疎O(k log k)以下
    template<class R=List> int add_ge(const R& t, double rhs) { return add_row(t,rhs,inf); }
    // 等式を追加する 密O(n)、疎O(k log k)以下
    template<class R=List> int add_eq(const R& t, double rhs) { return add_row(t,rhs,rhs); }
    // 指定した変数の合計に上下限を課す（重複は加算） O(k log k)以下
    template<class R=std::initializer_list<int>> int add_sum(const R& ids, double lo, double hi) {
        std::vector<Term> terms;
        for (int j : ids) terms.push_back({j,1});
        return add_row(terms,lo,hi);
    }
    // 目的関数全体を最小化向きに設定する O(n+k log k)
    template<class R=List> void minimize(const R& t, double offset=0) { if (model_.objective(t,offset,-1)) reset(); }
    // 目的関数全体を最大化向きに設定する O(n+k log k)
    template<class R=List> void maximize(const R& t, double offset=0) { if (model_.objective(t,offset,1)) reset(); }
    // 目的係数を1つ設定する O(1)
    void set_objective_coefficient(int j, double c) { if (model_.set_objective_coefficient(j,c)) reset(); }
    // 目的定数を設定して探索を引き継ぐ O(1)
    void set_objective_offset(double offset) { model_.set_objective_offset(offset); }
    // 行の上下限を設定する 通常O(1)、純LPの最適点の初回検算O(n+m+非ゼロ数)、以降O(行の非ゼロ数)
    void set_row_bounds(int i, double lo, double hi) { if (model_.set_row_bounds(i,lo,hi)) reset(); }
    // 片側制約または等式の右辺を設定する 通常O(1)、純LPの最適点の初回検算O(n+m+非ゼロ数)、以降O(行の非ゼロ数)
    void set_rhs(int i, double rhs) { if (model_.set_rhs(i,rhs)) reset(); }
    // 行の係数全体を置き換える 密O(n)、疎O(k log k)以下
    template<class R=List> void set_row_terms(int i, const R& t) { if (model_.set_row_terms(i,t)) reset(); }
    // 変数域を置き換え、整数域・二値域と交差する O(1)
    void set_var_bounds(int j, double lo, double hi) {
        assert(0 <= j && j < model_.n());
        Variable& v = variables_[j];
        const Box b = domain(v.kind, lo, hi);
        const bool empty = b.lo > b.hi;
        if (empty == v.empty && (empty || model_.vars_[j] == b)) return;
        // 空域の列だけ印を付け、通常の上下限は元LPに一か所だけ持つ
        empty_ += static_cast<int>(empty) - static_cast<int>(v.empty);
        v.empty = empty;
        model_.set_var_bounds(j, empty ? 0 : b.lo, empty ? 0 : b.hi);
        reset();
    }
    // 元変数順の完成案を検査し、適合すればtrueを返す O(n+m+非ゼロ数)
    bool offer_solution(std::span<const double> x) {
        if (integers_.empty()) return model_.offer_solution(x);
        refresh();
        bool valid = accept(x);
        if (valid && status_ == Status::Infeasible) status_ = Status::NumericalFailure;
        return valid;
    }
    // 期限内で求解または再開する 最悪は整数域の組合せに指数的、1ピボットO(mn)
    Result solve(Options opt={}) { return solve_impl(opt, nullptr); }
    // 指定URBGを消費せず決定的に求解する 最悪指数時間、1ピボットO(mn)
    template<std::uniform_random_bit_generator G> Result solve(Options opt, G&) { return solve(opt); }
    // 一部の整数を固定した局所問題を解く O(n+k+行数+非ゼロ数)+LP作業表の複製・求解時間
    template<class R=std::initializer_list<Fix>> Result solve_fixed(const R& fixes, Options opt={}) {
        const auto end=LP::deadline(opt);
        if (empty_ || status_ == Status::Infeasible) return {Status::Infeasible,{},{}};
        // 実際に域を狭める最初の指定でだけ局所域を複製する。重複指定の矛盾もここで検査する
        if (dirty_ && !LP::expired(end)) refresh();
        const Point* parent = dirty_ ? nullptr : best();
        bool matches = parent != nullptr;
        std::vector<Box> box;
        for (const Fix f : fixes) {
            assert(0<=f.var && f.var<model_.n() && variables_[f.var].kind && f.value >= -limit && f.value <= limit);
            const double v = static_cast<double>(f.value);
            const Box b = box.empty() ? model_.vars_[f.var] : box[f.var];
            if (v < b.lo || v > b.hi) return {Status::Infeasible,{},{}};
            if (b.lo == b.hi) continue;
            if (box.empty()) box = model_.vars_;
            box[f.var] = {v,v};
            matches = matches && parent->x[f.var] == v;
        }
        // 同じ問題なら親の探索を続ける。終了済みなら時間予算ゼロでも解と境界を引き継ぐ
        if (box.empty()) return solve({.deadline=end, .want_bound=opt.want_bound});
        if (LP::expired(end)) return {Status::TimeLimit,matches ? result(false).feasible : std::nullopt,{}};
        // 親の点が固定指定に合えばその点が実行可能候補になる。合わないときだけ行の矛盾を探す
        if (matches) {
            // この点自身の達成値が全域の保証境界に届けば、固定後も最適。目的定数を除いた同じ単位で比較する
            if (status_ == Status::Optimal && std::isfinite(bound_) && safe_ >= bound_ &&
                certified(parent->x) >= bound_) return result(opt.want_bound);
        } else {
            for (const auto& row : model_.rows_) {
                if (LP::expired(end)) return {Status::TimeLimit,{},{}};
                if (excludes_box(row, box)) return {Status::Infeasible,{},{}};
            }
        }
        // 全ての整数が定数なら分枝や追加の競合制約がなく、別の固定指定へLP基底を引き継げる
        const bool all_fixed = std::ranges::all_of(integers_, [&](int j) {
            return box[j].lo == box[j].hi;
        });
        // 元モデルと整数IDを一時的に局所側へ移す。親の探索木と解候補はそのまま保つ
        MixedIntegerLinearProgram local;
        auto exchange_model = [&] {
            std::swap(local.model_, model_);
            local.variables_.swap(variables_);
            local.integers_.swap(integers_);
        };
        exchange_model();
        local.model_.vars_.swap(box);
        if (matches) local.offer_solution(parent->x);
        auto out=local.solve_impl({.deadline=end,.want_bound=opt.want_bound}, all_fixed ? &fixed_basis_ : nullptr);
        // 親の変数域を戻してから、局所解を元モデルでも検査する
        local.model_.vars_.swap(box);
        exchange_model();
        if (out.feasible) offer_solution(out.feasible->x);
        return out;
    }
    // 決定的な局所求解をユーザー指定URBGとともに呼ぶ O(n+k+行数+非ゼロ数)+LP作業表の複製・求解時間
    template<class R=std::initializer_list<Fix>, std::uniform_random_bit_generator G>
    Result solve_fixed(const R& fixes, Options opt, G&) { return solve_fixed(fixes,opt); }
    // 指定した離散変数と全連続変数を中心から再最適化する O(n+k+行数+非ゼロ数)+LP作業表の複製・求解時間
    template<class R=std::initializer_list<int>> Result solve_near(std::span<const double> center, const R& free_ids, Options opt={}) {
        const auto end=LP::deadline(opt);
        assert(std::ssize(center)==model_.n());
        std::vector<char> free(model_.n());
        for (int j : free_ids) { assert(0<=j && j<model_.n() && variables_[j].kind); free[j]=1; }
        // 自由な離散変数の補集合だけを固定し、連続成分は読み取らない
        std::vector<Fix> fixes;
        for (int j : integers_) if (!free[j]) {
            assert(std::isfinite(center[j]) && std::abs(center[j])<=limit && std::trunc(center[j])==center[j]);
            fixes.push_back({j,static_cast<std::int64_t>(center[j])});
        }
        return solve_fixed(fixes,{.deadline=end,.want_bound=opt.want_bound});
    }
    // 決定的な近傍求解をユーザー指定URBGとともに呼ぶ O(n+k+行数+非ゼロ数)+LP作業表の複製・求解時間
    template<class R=std::initializer_list<int>, std::uniform_random_bit_generator G>
    Result solve_near(std::span<const double> center,const R& ids,Options opt,G&) { return solve_near(center,ids,opt); }
};
} // namespace mixed_integer_linear_programming

#if __INCLUDE_LEVEL__ == 0
namespace {
using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;
using S = M::Status;
void check(bool ok, const char* label) {
    if (!ok) { std::cerr << "テスト失敗 " << label << '\n'; std::abort(); }
}
void expect(const M::Result& r, double value) {
    if (!(r.status == S::Optimal && r.feasible && std::abs(r.feasible->objective-value)<1e-7)) {
        std::cerr << "期待値 " << value << " 結果 " << r << '\n'; std::abort();
    }
}
void discrete_neighborhoods() {
    // 二択の競合を、0と1の入替・係数・変数IDの順を変えた表現で全列挙と比較する
    std::mt19937 rng(160331);
    for (int seed = 0; seed < 240; ++seed) {
        M p;
        constexpr int n = 9;
        const int flip = static_cast<int>(rng() % 512);
        std::array<int,n> value{};
        for (int j = 0; j < n; ++j) {
            if (j % 2) p.add_binary(); else p.add_integer(0,1);
            value[j] = 1 + static_cast<int>(rng() % 19);
        }
        std::vector<std::pair<int,int>> forbidden;
        for (int a = 0; a < n; ++a) for (int b = 0; b < a; ++b) {
            if (rng()%5 >= 2) continue;
            forbidden.emplace_back(a,b);
            const double x = 1 + static_cast<int>(rng()%5), y = 1 + static_cast<int>(rng()%5);
            const bool fa = ((flip>>a)&1) != 0, fb = ((flip>>b)&1) != 0;
            const double u = std::max(x,y) - (fa ? x : 0) - (fb ? y : 0);
            if (seed%2) p.add_le({{a,fa?-x:x},{b,fb?-y:y}},u);
            else p.add_ge({{b,fb?y:-y},{a,fa?x:-x}},-u);
        }
        std::vector<M::Term> cost;
        double offset=0;
        for(int j=0;j<n;++j) {
            const bool inverted=((flip>>j)&1)!=0;
            cost.push_back({j,inverted ? -double(value[j]) : double(value[j])});
            if(inverted) offset+=value[j];
        }
        p.maximize(cost,offset);
        int best=0;
        for(int mask=0;mask<(1<<n);++mask) {
            bool feasible=true;
            for(auto [a,b]:forbidden) if (((mask>>a)&(mask>>b)&1)!=0) {feasible=false;break;}
            if(!feasible)continue;
            int score=0;
            for(int j=0;j<n;++j) if((mask>>j)&1)score+=value[j];
            best=std::max(best,score);
        }
        auto r=p.solve({.want_bound=true});
        expect(r,best);
        check(r.objective_bound && *r.objective_bound >= best,"符号を変えた競合の上界");
    }
    // 負値と片側無限の一般整数域でも、中断後に端点と反対の側を探索できる
    for(int sign : {-1,1}) {
        M p;
        int a=p.add_integer(sign>0 ? 0. : -M::inf,sign>0 ? M::inf : 0.), b=p.add_integer(-5,8);
        p.add_le({{a,2.*sign},{b,3}},14.5);
        p.add_le({{a,3.*sign},{b,-2}},16.5);
        p.maximize({{a,6.*sign},{b,4}});
        (void)p.solve({.time_limit_us=0});
        int best=-1000;
        for(int x=0;x<=20;++x)for(int y=-5;y<=8;++y)
            if(2*x+3*y<=14.5 && 3*x-2*y<=16.5)best=std::max(best,6*x+4*y);
        expect(p.solve(),best);
    }
}

void local_screen_regression() {
    // 通常の積和では 1 が消える。固定域を不可能とする前に外向きの境界で検算する
    for (double sign : {-1., 1.}) {
        M p;
        for (int i = 0; i < 3; ++i) p.add_binary();
        p.add_eq({{0, sign * 1e16}, {1, sign}, {2, -sign * 1e16}}, sign);
        const auto r = p.solve_fixed({{0,1}, {1,1}, {2,1}});
        check(r.status != S::Infeasible && r.feasible &&
              r.feasible->x == std::vector<double>({1,1,1}), "相殺を伴う固定域");

        M fixed;
        for (int i = 0; i < 3; ++i) fixed.add_integer(1,1);
        fixed.maximize(std::array{sign * 1e16, sign, -sign * 1e16});
        const auto best = fixed.solve({.want_bound=true});
        expect(best, sign);
        check(best.objective_bound && *best.objective_bound >= sign, "固定点での外向き目的境界");
    }
    // 純LPとして求解済みのモデルに整数を追加しても、部分求解と親の域を混同しない
    M p;
    const int x = p.add_var(0,6);
    p.maximize({{x,1}});
    expect(p.solve(),6);
    const int y = p.add_binary();
    const int row = p.add_le({{x,1}, {y,3}},5);
    p.maximize({{x,1},{y,4}});
    for (int rhs = 3; rhs <= 6; ++rhs) {
        p.set_rhs(row,rhs);
        expect(p.solve_fixed({{y,0}}, {.want_bound=true}),rhs);
        expect(p.solve_fixed({{y,1}}, {.want_bound=true}),rhs+1);
        expect(p.solve({.want_bound=true}),rhs+1);
    }
    // 無限端のある変数で補完できる固定を、有限の大きさの不足と混同しない
    M free;
    const int a = free.add_binary(), b = free.add_var(-M::inf, M::inf);
    free.add_eq({{a,2}, {b,-3}},1);
    free.minimize({{b,1}});
    expect(free.solve_fixed({{a,1}}),1./3);
    expect(free.solve_fixed({{a,0}}),-1./3);
}

void fixed_basis_regression() {
    // 固定する二値・一般整数を変え、連続配分の最適値を解析解と照合する
    M p;
    int on = p.add_binary(), lots = p.add_integer(-2,3);
    int a = p.add_var(0,4), b = p.add_var(0,4);
    int row = p.add_eq({{a,1},{b,1},{on,-2},{lots,-1}},3);
    p.minimize({{on,2},{lots,.25},{a,2},{b,1}});
    int demand = 3, capacity = 4;
    for (int turn = 0; turn < 72; ++turn) {
        // 目的定数だけの編集と、作業用基底を破棄すべきモデル編集の両方を試す
        const double offset = turn % 2 ? 0.25 : -4.;
        p.set_objective_offset(offset);
        if (turn == 24) { demand = 4; p.set_rhs(row,demand); }
        if (turn == 48) { capacity = 3; p.set_var_bounds(b,0,capacity); }
        const int k = (turn / 2) % 6 - 2, y = turn % 2;
        const int total = demand + 2*y + k;
        const auto r = p.solve_fixed({{lots,k},{on,y}}, {.want_bound=true});
        if (total > 4 + capacity) {
            check(r.status == S::Infeasible && !r.feasible,"連続補完が不可能な固定");
        } else {
            const double z = 2*y + .25*k + total + std::max(0,total-capacity) + offset;
            expect(r,z);
            check(r.feasible->x[lots]==k && r.feasible->x[on]==y && r.objective_bound &&
                  *r.objective_bound<=z && *r.objective_bound>=z-1e-7,"固定域と目的境界");
            const auto same=p.solve_near(r.feasible->x,{}, {.want_bound=true});
            expect(same,z);
        }
        // 部分固定と全域探索を挟んでも、別の固定指定の状態が混ざらない
        if (turn%12 == 0) {
            const double z=.25*(-2) + demand-2 + std::max(0,demand-2-capacity) + offset;
            expect(p.solve_fixed({{on,0}}),z);
            expect(p.solve(),z);
        }
    }
    // 親のコピーで目的や行を編集しても、元モデルの固定求解を再開できる
    M copy=p;
    copy.maximize({{a,1}});
    expect(copy.solve_fixed({{on,0},{lots,-1}}),3);
    copy.set_row_terms(row,{{a,1}}); copy.set_rhs(row,2);
    expect(copy.solve_fixed({{on,1},{lots,3}}),2);
    auto old=p.solve_fixed({{on,0},{lots,0}});
    expect(old,5.25);
}

void branch_orders() {
    // 緩和解が容量6の品物を選んでも、整数最適解では容量5の2個に入れ替える
    for (int sign : {-1, 1}) {
        M p;
        const int a = p.add_binary(), b = p.add_binary(), c = p.add_binary();
        std::vector<M::Term> load{{a,6.*sign},{b,5.*sign},{c,5.*sign}};
        if (sign > 0) p.add_le(load,10);
        else p.add_ge(load,-10);
        p.maximize({{a,13},{b,10},{c,10}});
        auto r = p.solve({.want_bound=true});
        expect(r,20);
        check(r.feasible->x == std::vector<double>({0,1,1}),"初めの整数案と両立しない最適解");
        check(r.objective_bound && *r.objective_bound >= 20,"反対側の枝を含む上界");
        // 制約の向きも変更し、新しいモデルの下で最小化と局所再最適化を確かめる
        p.set_row_bounds(0, sign > 0 ? 11 : -M::inf, sign > 0 ? M::inf : -11);
        p.minimize({{a,13},{b,10},{c,10}});
        expect(p.solve(),23);
        expect(p.solve_fixed({{c,0}}),23);
    }
}

void scenarios() {
    M p;
    const int open=p.add_binary(), count=p.add_integer(0,3), local=p.add_var(), out=p.add_var();
    p.add_le({{count,1},{open,-3}},0);
    p.add_le({{local,1},{count,-3}},0);
    int demand=p.add_sum({local,out},6.5,6.5);
    p.minimize({{open,4},{count,3},{local,1},{out,5}});
    check(!p.offer_solution(std::array{.5,1.,3.,3.5}),"整数の検査");
    check(!p.offer_solution(std::array{0.,0.}),"長さの検査");
    check(p.offer_solution(std::array{0.,0.,0.,6.5}),"完成案");
    check(p.solve({.time_limit_us=0}).feasible->objective==32.5,"初期計画の読取り");
    auto fixed=p.solve_fixed({{open,1},{count,2}}, {.want_bound=true});
    expect(fixed,18.5);
    check(fixed.objective_bound && *fixed.objective_bound<=18.5,"固定問題の下界");
    std::mt19937 rng(81); auto initial=rng;
    expect(p.solve_near(std::array{1.,3.,-100.,-100.},{count},{},rng),18.5);
    expect(p.solve_fixed({{open,0},{open,0}}, {},rng),32.5);
    check(!p.solve_fixed({{open,0}}, {.time_limit_us=0}).feasible,"局所域にない解の排除");
    check(p.solve_fixed({{count,4}}).status==S::Infeasible,"域外固定");
    check(p.solve_fixed({{count,3},{count,1}}).status==S::Infeasible,"矛盾する固定");
    check(p.solve_fixed({{count,2},{open,0}}).status==S::Infeasible,"局所矛盾");
    auto global=p.solve({.want_bound=true},rng);
    expect(global,18.5); check(rng==initial,"決定的探索の乱数消費");
    check(!global.objective_bound || *global.objective_bound<=18.5,"全域境界");
    p.set_rhs(demand,7); check(!p.solve({.time_limit_us=0}).feasible,"編集直後");
    check(p.offer_solution(std::array{0.,0.,0.,7.}),"新需要の初期解");
    expect(p.solve(),20);
    p.set_objective_offset(3); expect(p.solve({.time_limit_us=0}),23);
    p.set_var_bounds(open,-5,.6); expect(p.solve(),38);
    p.set_var_bounds(open,.1,.9); check(p.solve().status==S::Infeasible,"空二値域");
    p.set_var_bounds(open,-10,10); expect(p.solve(),23);
    p.set_row_bounds(demand,3.,3.); expect(p.solve(),13);
    p.set_row_terms(demand,{{local,1},{out,2}});
    expect(p.solve(),10.5); p.set_objective_coefficient(out,2); expect(p.solve(),6);
    p.maximize(std::array{0,0,1,0}); expect(p.solve(),3);
    expect(p.solve_near(global.feasible->x,{}),3);
    check(std::abs(global.feasible->objective-18.5)<1e-8 && std::abs(global.feasible->x[out]-.5)<1e-8,"返却値の独立性");
    p.add_var(2,2); auto grown=p.solve(); expect(grown,3);
    check(grown.feasible->x.size()==5,"変数の追加");
    std::vector<M::Fix> empty;
    expect(p.solve_fixed(empty),3);
}
void edges() {
    M e; expect(e.solve(),0);
    M p; int x=p.add_integer(-3.9,4.1); p.maximize({{x,2}});
    expect(p.solve({.want_bound=true}),8);
    M z; int k=z.add_integer(); z.maximize({{k,1}}); check(z.solve().status==S::Unbounded,"整数非有界");
    z.add_eq({{k,2}},1); check(z.solve().status==S::Infeasible,"整数のみ矛盾");
    M b; int i=b.add_binary(), j=b.add_var(); b.add_eq({{i,2}},1); b.maximize({{j,1}});
    check(b.solve().status==S::Infeasible,"緩和だけ非有界");
    M cont(2);cont.add_sum(std::array{0,1},1,1);cont.maximize(std::array{2,1});
    expect(cont.solve_fixed({}),2);check(cont.solve({.time_limit_us=0}).feasible.has_value(),"純LPの局所解登録");
    expect(cont.solve(),2);
    M zero; zero.add_binary(); zero.add_sum({},1,2);check(zero.solve().status==S::Infeasible,"空行");
    M dup;dup.add_binary();dup.add_sum({0,0},2,2);dup.maximize({{0,1},{0,2}});expect(dup.solve(),3);
    M free;free.add_integer(-M::inf,M::inf);free.add_ge({{0,2}},-5);free.minimize({{0,1}});
    expect(free.solve(),-2);
    M bad;bad.add_integer(0.1,0.9);check(bad.solve().status==S::Infeasible,"空整数域");
    bad.set_var_bounds(0,-2,0);expect(bad.solve(),0);
    M near;near.add_binary();near.add_eq({{0,1}},1.-1e-9);near.offer_solution(std::array{1.});
    auto tiny=near.solve({.want_bound=true}); check(tiny.status==S::NumericalFailure && tiny.feasible,"許容差内の点と矛盾証明");
    M prec;
    prec.add_binary(); prec.add_var(0,10);
    prec.add_le({{0,1},{1,1}},3.5); prec.maximize({{0,2},{1,1}},1e16);
    auto shifted=prec.solve({.want_bound=true});
    check(shifted.feasible && shifted.feasible->x[0]==1,"目的定数と整数解の順位");
    prec.set_objective_offset(0);
    expect(prec.solve({.time_limit_us=0}),4.5);
    struct Engine {
        Engine()=default;
        Engine(const Engine&)=delete;
        static constexpr unsigned min(){return 3;}
        static constexpr unsigned max(){return 190;}
        unsigned operator()(){std::abort();}
    } engine;
    expect(prec.solve({},engine),4.5);
    expect(prec.solve_fixed({{0,0}}, {},engine),3.5);
    expect(prec.solve_near(shifted.feasible->x,{0},{},engine),4.5);
    M show(23);
    std::ostringstream os;
    os << show.solve();
    check(os.str().find("... (+3)") != std::string::npos, "配列の表示上限と省略件数");
}
// 3つの整数を全列挙し、残る連続変数1つの区間を独自に交差して最適値を確定する
void random_oracle() {
    std::mt19937 rng(487);
    auto ri=[&](int l,int h){ return std::uniform_int_distribution<int>(l,h)(rng); };
    for (int trial=0;trial<600;++trial) {
        M p; p.add_binary();p.add_integer(-2,2);p.add_integer(0,3);p.add_var(-2,3);
        struct Row { std::array<int,4> a; int lo,hi; };
        std::vector<Row> rs;
        for (int m=ri(1,6);m-->0;) {
            Row row{};for(int& a:row.a)a=ri(-3,3);
            row.lo=ri(-7,0);row.hi=ri(0,7);
            if (ri(0,5)==0) row.lo=row.hi=ri(-4,4);
            rs.push_back(row);p.add_row(row.a,row.lo,row.hi);
        }
        std::array<int,4> c; for(int& a:c)a=ri(-4,4);
        const int sign=ri(0,1)?1:-1; const int offset=ri(-10,10);
        if(sign>0)p.maximize(c,offset);else p.minimize(c,offset);
        for(int pass=0;pass<2;++pass) {
            if(pass) { rs[0].lo=ri(-8,1);rs[0].hi=ri(2,8);p.set_row_bounds(0,rs[0].lo,rs[0].hi); }
            double peak=-M::inf;
            for(int a=0;a<=1;++a)for(int b=-2;b<=2;++b)for(int k=0;k<=3;++k) {
                double lo=-2,hi=3;
                for(const auto& row:rs) {
                    const int sum=row.a[0]*a+row.a[1]*b+row.a[2]*k;
                    if(!row.a[3]) {if(sum<row.lo || sum>row.hi)lo=M::inf;continue;}
                    double l=double(row.lo-sum)/row.a[3],h=double(row.hi-sum)/row.a[3];
                    if(l>h)std::swap(l,h);
                    lo=std::max(lo,l);hi=std::min(hi,h);
                }
                if(lo<=hi) peak=std::max(peak,sign*(offset+c[0]*a+c[1]*b+c[2]*k+c[3]*(sign*c[3]>0?hi:lo)));
            }
            const auto r=p.solve({.want_bound=true});
            if(peak==-M::inf) check(r.status==S::Infeasible && !r.feasible,"列挙・矛盾");
            else {
                expect(r,sign*peak);
                check(!r.objective_bound || sign * *r.objective_bound>=peak-1e-10,"列挙・境界");
                auto& v=r.feasible->x;
                check(v.size()==4 && v[0]==std::round(v[0]) && v[1]==std::round(v[1]) && v[2]==std::round(v[2]),"列挙・整数性");
                for(const auto& row:rs) {
                    double act=std::inner_product(row.a.begin(),row.a.end(),v.begin(),0.);
                    check(act>=row.lo-1e-7 && act<=row.hi+1e-7,"列挙・行違反");
                }
            }
        }
    }
}
void review_regressions() {
    // 同じ数式を別の順序や表現で設定しても、0予算で直前の解・境界が読める
    M p;
    const int a = p.add_binary(), b = p.add_binary();
    const int row = p.add_le({{a,1},{b,1}},1);
    p.minimize({{a,-1},{b,-2}});
    expect(p.solve({.want_bound=true}),-2);
    p.set_rhs(row,1);
    p.set_row_bounds(row,-M::inf,1);
    p.set_row_terms(row,{{b,.25},{a,1},{b,.75}});
    p.set_objective_coefficient(a,-1);
    p.set_var_bounds(a,-10,10);
    p.minimize(std::array{-1,-2},7);
    auto same = p.solve({.time_limit_us=0,.want_bound=true});
    expect(same,5);
    check(same.objective_bound == 5,"再設定後の最小化境界");
    p.maximize(std::array{-1,-2},7);
    auto invalid = p.solve({.time_limit_us=0,.want_bound=true});
    check(invalid.status==S::TimeLimit && !invalid.feasible && !invalid.objective_bound,"目的向き変更");
    expect(p.solve({.want_bound=true}),7);
    p.maximize({{b,-2},{a,-1}},2);
    expect(p.solve({.time_limit_us=0,.want_bound=true}),2);

    // 固定された連続値を整数方向にわずかに丸めると、非有界の出発点を失う
    const double delta = 0x1p-30;
    for (int sign : {-1,1}) {
        M q;
        q.add_binary(); q.add_var(1+delta,1+delta); q.add_var();
        if (sign>0) q.maximize({{2,1}}); else q.minimize({{2,-1}});
        auto r = q.solve({.want_bound=true});
        check(r.status==S::Unbounded && !r.objective_bound && r.feasible &&
              r.feasible->x[1]==1+delta,"丸め前の非有界出発点");
        check(q.offer_solution(std::array{0.,1.,10.}),"許容差内の外部候補");
        r = q.solve({.time_limit_us=0,.want_bound=true});
        check(r.status==S::Unbounded && r.feasible && r.feasible->x[1]==1+delta,"確定した出発点の保存");
        q.set_var_bounds(2,0,2);
        expect(q.solve(),sign*2);
    }

    // 許容差内の9e-9に大きい係数を掛けても、目的上界1を超えた候補を最適点として返さない
    for (int sign : {-1,1}) {
        M q;
        q.add_binary(); q.add_var(0,0); q.add_var(0,1);
        if (sign>0) q.maximize({{1,1e12},{2,1}}); else q.minimize({{1,-1e12},{2,-1}});
        check(q.offer_solution(std::array{0.,9e-9,0.}),"許容差内の高得点案");
        auto r = q.solve({.want_bound=true});
        expect(r,sign);
        check(r.objective_bound==sign && r.feasible->x[1]==0,"境界と両立する達成点");
        q.offer_solution(std::array{1.,9e-9,1.});
        expect(q.solve({.time_limit_us=0}),sign);
    }
    // 保守的な達成値が2から2.5に強まっても、既知の実得点3を失わない
    M cancellation;
    cancellation.add_binary();
    for (int j=0;j<3;++j) cancellation.add_var(0,1);
    cancellation.maximize(std::array{1e16,3.,-1e16,2.5});
    cancellation.offer_solution(std::array{1.,1.,1.,0.});
    cancellation.offer_solution(std::array{0.,0.,0.,1.});
    check(cancellation.solve({.time_limit_us=0}).feasible->objective==3,"達成値の丸めと候補順位");

    // 固定葉の連続部分では、共通分母で検証された非有界の出発点を利用できる
    M fractional;
    fractional.add_binary(); fractional.add_var(); fractional.add_var();
    fractional.add_eq({{1,3}},1);
    fractional.maximize({{2,1}});
    auto ray=fractional.solve_fixed({{0,1}});
    check(ray.status==S::Unbounded && ray.feasible && ray.feasible->x[0]==1 &&
          ray.feasible->x[1]==1./3,"有理数出発点の固定葉");
    // 証明用の点を持たない定数目的・複数の空域を区別する
    M c;
    c.add_integer(.25,.75); c.add_binary(); c.set_var_bounds(1,1.2,1.8);
    c.set_var_bounds(0,0,1);
    check(c.solve().status==S::Infeasible,"未解消の空域");
    c.set_var_bounds(1,0,1);
    c.add_ge({{0,1},{1,1}},1);
    c.maximize({},-3);
    check(c.offer_solution(std::array{0.,1.}),"定数目的の持ち込み解");
    auto constant = c.solve({.want_bound=true});
    expect(constant,-3);
    check(constant.objective_bound == -3,"定数目的の全体境界");
    c.set_rhs(0,2+delta);
    check(c.offer_solution(std::array{1.,1.}),"定数目的の許容差内の点");
    check(c.solve().status==S::NumericalFailure,"許容差だけの点で確定しない");
}
// 編集と局所求解を交互に行い、各回とも3つの整数を直接列挙して検査
void edit_oracle() {
    std::mt19937 rng(1557);
    auto number=[&](int lo,int hi){ return std::uniform_int_distribution<int>(lo,hi)(rng); };
    for (int seed=0;seed<40;++seed) {
        M p;
        p.add_binary(); p.add_integer(-2,2); p.add_integer(0,3);
        std::array<int,3> cost{1,-2,3}, row{1,1,-1};
        int lo=-2, hi=3, kmin=-2, kmax=2, offset=0, sign=1;
        p.add_row(row,lo,hi);
        p.maximize(cost);
        for (int turn=0;turn<40;++turn) {
            switch (number(0,4)) {
                case 0:
                    kmin=number(-2,1); kmax=number(kmin,2);
                    p.set_var_bounds(1,kmin,kmax); break;
                case 1:
                    lo=number(-5,0); hi=number(0,5);
                    p.set_row_bounds(0,lo,hi); break;
                case 2:
                    for (int& a : row) a=number(-2,2);
                    p.set_row_terms(0,row); break;
                case 3: {
                    int j=number(0,2); cost[j]=number(-4,4);
                    p.set_objective_coefficient(j,cost[j]); break;
                }
                default:
                    offset=number(-5,5); sign=number(0,1)?1:-1;
                    if (sign>0) p.maximize(cost,offset); else p.minimize(cost,offset);
            }
            int fix=number(0,1);
            int global=-1000, local=-1000;
            for (int a=0;a<=1;++a) for (int k=kmin;k<=kmax;++k) for (int j=0;j<=3;++j) {
                int lhs=a*row[0]+k*row[1]+j*row[2];
                if (lhs<lo || hi<lhs) continue;
                int price=sign*(offset+a*cost[0]+k*cost[1]+j*cost[2]);
                global=std::max(global,price);
                if (a==fix) local=std::max(local,price);
            }
            auto verify=[&](const M::Result& r,int optimum,bool fixed){
                if (optimum==-1000) {
                    check(r.status==S::Infeasible && !r.feasible,"編集系列の空領域");
                    return;
                }
                expect(r,sign*optimum);
                check(!r.objective_bound || sign * *r.objective_bound>=optimum,"編集系列の境界");
                const auto& x=r.feasible->x;
                auto dot=[&](const auto& v){return std::inner_product(x.begin(),x.end(),v.begin(),0.);};
                check(x.size()==3 && (!fixed || x[0]==fix) &&
                      (x[0]==0 || x[0]==1) && x[1]==std::round(x[1]) && x[2]==std::round(x[2]) &&
                      kmin<=x[1] && x[1]<=kmax && 0<=x[2] && x[2]<=3 &&
                      lo<=dot(row) && dot(row)<=hi && dot(cost)+offset==sign*optimum,"編集系列の返却点");
            };
            if (turn%2) verify(p.solve_near(std::array{double(fix),0.,0.},{1,2},{.want_bound=true}),local,true);
            else verify(p.solve_fixed({{0,fix}},{.want_bound=true}),local,true);
            verify(p.solve({.want_bound=true}),global,false);
        }
    }
}
void unchanged_domain() {
    // 重複係数の行を含む整数問題で、親と同じ局所域なら最適性と境界を引き継ぐ
    M p;
    p.add_integer(0,2);
    p.add_integer(1,1);
    p.add_le({{0,0x1p53},{0,1},{0,-0x1p53}},1);
    p.maximize({{0,2},{1,3}});
    const auto parent = p.solve_fixed({}, {.want_bound=true});
    expect(parent,5);
    const M::Options now{.time_limit_us=0,.want_bound=true};
    const auto verify = [&](const M::Result& r) {
        expect(r,5);
        check(r.objective_bound == 5 && r.feasible->x == parent.feasible->x, "同じ域で親の解と境界を再利用");
    };
    verify(p.solve(now));
    verify(p.solve_fixed({{1,1},{1,1}}, now));
    verify(p.solve_near(parent.feasible->x, {0,1}, now));
    check(p.solve_fixed({{1,0}}, now).status == S::Infeasible, "既に固定された域との矛盾");
    expect(p.solve_fixed({{0,0}}),3);
    verify(p.solve(now));

    // 解が存在しない問題、有限の最適値がない問題でも確定状態を再利用する
    M impossible;
    impossible.add_binary();
    impossible.add_ge({{0,1}},2);
    check(impossible.solve().status == S::Infeasible && impossible.solve_fixed({},now).status == S::Infeasible,
          "局所域が同じ実行不能問題");
    M ray;
    ray.add_var();
    ray.maximize({{0,1}});
    check(ray.solve().status == S::Unbounded && ray.solve_fixed({},now).status == S::Unbounded,
          "局所域が同じ非有界問題");
}

void proven_subdomains() {
    M p;
    p.add_binary();
    p.add_binary();
    const int row=p.add_eq({{0,2}},1);
    const M::Options now{.time_limit_us=0, .want_bound=true};
    check(p.solve().status == S::Infeasible, "整数域での矛盾");
    const auto empty=p.solve_fixed({{1,0}},now);
    check(empty.status == S::Infeasible && !empty.feasible && !empty.objective_bound,
          "親の実行不能証明を固定域でも再利用");
    // 親の目的定数・制約を編集した場合も、固定に合う点と合わない点を区別する
    p.set_rhs(row,2);
    p.minimize({{0,-3},{1,1}},17);
    expect(p.solve({.want_bound=true}),14);
    p.set_objective_offset(18);
    const auto same=p.solve_fixed({{0,1},{0,1}}, {.want_bound=true});
    expect(same,15);
    check(same.objective_bound == 15 && same.feasible->x == std::vector<double>({1,0}),"局所の最適点と下界");
    expect(p.solve_fixed({{1,1}}),16);
    check(p.solve_fixed({{0,0}}).status == S::Infeasible,"親の最適点を除外する固定");
    expect(p.solve(now),15);

    // 別の点が保証境界を達成しても、固定に合う点が許容差内でしか実行可能でなければ証明に使えない
    M soft;
    soft.add_binary();
    soft.add_var(0,0);
    soft.add_le({{0,1}},1.-1e-9);
    soft.maximize({{1,1}});
    expect(soft.solve({.want_bound=true}),0);
    check(soft.offer_solution(std::array{1.,1e-9}),"許容差内の局所候補");
    const auto constrained=soft.solve_fixed({{0,1}}, {.want_bound=true});
    check(constrained.status == S::NumericalFailure || constrained.status == S::Infeasible,
          "別の点の達成値で局所最適を宣言しない");
}

void resume() {
    M p;
    std::vector<int> weights, values;
    for(int i=0;i<24;++i) { p.add_binary();weights.push_back(2+(i*37)%19);values.push_back(8+(i*23)%31); }
    p.add_le(weights,71);p.maximize(values);
    std::vector<int> dp(72);
    for(int i=0;i<24;++i)for(int k=71;k>=weights[i];--k)dp[k]=std::max(dp[k],dp[k-weights[i]]+values[i]);
    M::Result r=p.solve({.deadline=M::Clock::now()-std::chrono::seconds(1)});
    check(r.status==S::TimeLimit,"期限経過");
    double prev=-M::inf;
    for(int turn=0;turn<200 && r.status==S::TimeLimit;++turn) {
        const M::Options turn_budget{.time_limit_us=200,.want_bound=true};
        r=turn%2 ? p.solve_fixed({},turn_budget) : p.solve(turn_budget);
        if(r.feasible) {check(r.feasible->objective>=prev,"再開の暫定解");prev=r.feasible->objective;}
        if(r.objective_bound)check(*r.objective_bound>=dp.back(),"途中の境界");
        if(turn==0) { auto sub=p.solve_fixed({{0,0}}, {.time_limit_us=30});(void)sub; }
    }
    if(r.status==S::TimeLimit)r=p.solve();
    expect(r,dp.back());
}
}
int main() {
    local_screen_regression(); fixed_basis_regression(); discrete_neighborhoods(); branch_orders(); scenarios(); edges(); review_regressions(); random_oracle(); edit_oracle(); unchanged_domain(); proven_subdomains(); resume();
    std::cout<<"MILP scenarios, 4400 oracle comparisons, deadlines and resume OK\n";
}
#endif
