/*
 * project_selection  二値の選択と依存関係を最小カットで厳密に解く（C++20、標準ライブラリのみ）
 *
 * 【何を返すか】
 *   選ぶ = true = 1、選ばない = false = 0。変数番号は 0 始まり。
 *   最大化するのは「スコアと利益の合計 − 費用の合計」。費用だけなら最小費用は -a.max_score。
 *   solve() の結果 a が a.feasible == false なら必須条件が矛盾し、状態配列は空。
 *   解が複数あるとき、a.state は全最適解で共通して選ぶ変数だけを選んだ最適解。
 *   各 solve はその時点の条件で解き直す。解いた後の条件追加も可能。
 *
 * 【最短例】 収益 8 と 6 の案件が、費用 3 の設備を共用する
 *   project_selection ps(std::vector<long long>{8, -3, 6});
 *   ps.add_implication(0, 1);
 *   ps.add_implication(2, 1);
 *   auto a = ps.solve();                      // 最大値 11、全て選択
 *   if (a.feasible && a.state[1]) { ... }     // 設備を設置する場合の処理
 *
 * 【問題を組み立てる】 以下の各例は独立。利益・費用は加算され、既存の値を上書きしない。
 *
 * 1. 利益、費用、必須条件、違約金
 *   project_selection<> ps(4);                // 変数 0..3。引数なしなら 0 個で開始
 *   ps.add_constant_score(2);                 // どの解にも +2
 *   ps.add_score(0, -3, 10);                 // 0 を選ばなければ -3、選べば +10
 *   ps.add_costs(1, 6, 2);                   // 1 を選ばなければ費用 6、選べば費用 2
 *   ps.add_gain(2, true, 5);                 // 2 を選べば +5
 *   ps.add_cost(3, false, 4);                // 3 を選ばなければ費用 4
 *   int facility = ps.add_variable(-7);      // 選ぶと費用 7 の変数を追加。番号は 4
 *   ps.force(0, true);                       // 0 を必ず選ぶ
 *   ps.add_implication(0, facility);         // 0 には設備が必須
 *   ps.add_soft_implication(1, 2, 7);        // 1 を選んで 2 を選ばないと違約金 7
 *   ps.add_equal(2, 3);                      // 2 と 3 は同じ状態
 *
 * 2. 二変数項。表は (u,v) = 00, 01, 10, 11 の順。u == v の場合は 00 と 11 だけを使う。
 *   project_selection<> ps(3);
 *   ps.add_cost_if_different(0, 1, 5);       // 状態が異なると費用 5
 *   ps.add_gain_if_same(1, 2, 4);            // 状態が同じなら利益 4
 *   ps.add_pairwise_cost(0, 1, 0, 4, 6, 2); // 費用表。00 + 11 <= 01 + 10 が必要
 *   ps.add_pairwise_score(1, 2, 3, 0, 1, 4);// 得点表。00 + 11 >= 01 + 10 が必要
 *
 * 3. 固定費、セット利益、数量割引。各変数を集合に一度ずつ入れる。
 *   project_selection<> ps(3);
 *   std::vector<int> jobs{0, 1, 2};
 *   ps.add_gain_if_all(jobs, true, 20);      // 全て受注すれば +20
 *   ps.add_cost_if_any(jobs, true, 12);      // 一つ以上受注すれば一度だけ費用 12
 *   ps.add_count_cost(jobs, {0, 5, 8, 9});   // 受注数 0,1,2,3 の費用。追加の費用は順に 5,3,1
 *   // all と any の第 2 引数を false にすれば「選ばない」変数が対象。
 *   // 空集合の all は成立し、any は不成立。count は要素数 + 1 個の費用を渡す。
 *
 * 4. 多段階選択を他の条件と組み合わせる
 *   project_selection<> ps;
 *   int kit = ps.add_variable(-4);            // 設備費 4
 *   auto x = ps.add_levels({0, 2, 8});        // レベル 0,1,2 の得点。0 のみでもよい
 *   ps.add_implication(x[2], kit);           // レベル 2 以上なら設備が必要
 *   auto a = ps.solve();
 *   int k = x.value(a.state);                // k = 2、最大値 4
 *   // x[k] は「レベル k 以上」の変数番号。1 <= k <= x.max_level。
 *   // state には各閾値も登録順で入る。集合用の内部補助頂点は入らない。
 *
 * 5. 同点の扱い。最大フロー 1 回と残余グラフの逆向き探索で両端の解を得る
 *   project_selection ps(std::vector<long long>{7, -7, 2, -3});
 *   ps.add_implication(0, 1);
 *   auto r = ps.solve_range();               // 最大値 2。選択集合は {2} または {0,1,2}
 *   // r.feasible が true のとき、r.min_state と r.max_state はどちらも最適解。
 *   // min_state[v] が true なら必ず選ぶ。max_state[v] が false なら必ず選ばない。
 *   // 両者が異なる変数は解により変わる。各変数を独立に切り替えられるとは限らない。
 *
 * 【用途別の関数】 左右の頂点番号もそれぞれ 0 始まり。配列の重みや費用は負でもよい。
 *   auto a = maximum_weight_closure({8, -3, 6}, {{0, 1}, {2, 1}});
 *   // 最大重み閉包。a.maximum_weight, a.selected。依存関係に閉路があってもよい。
 *   auto b = minimum_binary_labeling({{5, 2}, {1, 4}}, {{0, 1, 0, 3, 3, 0}});
 *   // 燃やす埋める。単項費用と (u,v,00,01,10,11) の費用表。b.minimum_cost, b.state。
 *   auto c = maximum_score_monotone_levels({{0, 4, 7}, {0, 3, 5}}, {{0, 2, 1, 1}});
 *   // 項目 0 がレベル 2 以上なら項目 1 も 1 以上。c.maximum_score, c.level。
 *   auto d = minimum_weight_bipartite_vertex_cover({4, 7}, {5, 2}, {{0, 0}, {1, 0}, {1, 1}});
 *   // 全辺を覆う。d.minimum_weight, d.left_in_cover, d.right_in_cover。
 *   auto e = maximum_weight_bipartite_independent_set({4, 7}, {5, 2}, {{0, 0}, {1, 0}, {1, 1}});
 *   // 各辺の両端を同時に選ばない。e.maximum_weight, e.left_selected, e.right_selected。
 *
 * 【表現できる条件と計算量】
 *   単項と定数は符号自由。違約金、異なるときの費用、同じときの利益、all の利益、any の費用は非負。
 *   一般の二変数費用は劣モジュラ性が必要。別々の項では満たさず合計で満たす場合は先に表を足す。
 *   add_count_cost は差分が単調非増加の凹な費用に対応。例は数量割引や上限付き従量費。
 *   n 変数の表で差分が下がる点が b 個なら補助頂点 b 個と最大 n*b 本の変数間の辺を使う。
 *   一般の「ちょうど K 個」「少なくとも一つ」「両方は選べない」は直接表現できない。
 *   競合が二部グラフなら片側の状態を反転できる。上の二部グラフ用関数はこの変換を行う。
 *
 *   true は始点側。u から v への辺は u=true, v=false のときだけ切れる。
 *   各変数の単項差分を相殺し、正なら始点から、負なら終点への辺を作る。
 *   V は両端と補助頂点を含む頂点数、E は単項も含む辺数。反復型 Dinic 法で空間 O(V + E)。
 *
 * 【整数の範囲】 オーバーフロー検査は行わない。
 *   Cap は容量と戻り値の符号付き整数型、Calc は差・積・合計の計算型。既定はともに long long。
 *   ベクトルから型を推論すると Cap は要素型になる。大きな合計には long long の配列を使う。
 *   各容量と結果は Cap に、途中の式は Calc に、頂点数と逆辺を含む辺数は int に収める。
 *   変換後の有限な最小カット容量は Cap の最大値未満とする。有限容量の総和がそれ未満なら十分。
 *   Cap の最大値は必須制約の容量と流量上限に使う。途中だけ広げる場合は
 *   project_selection<long long, __int128_t> を指定する。
 */
#pragma once
#include <bits/stdc++.h>

template<class Cap = long long, class Calc = long long>
class project_selection {
public:
    struct result {
        bool feasible;
        Cap max_score;
        std::vector<bool> state;
    };

    struct optimal_range {
        bool feasible;
        Cap max_score;
        std::vector<bool> min_state, max_state;
    };

    struct levels {
        int first, max_level;

        // レベルが k 以上かを表す二値変数の番号を返す。O(1)
        int operator[](int k) const {
            assert(1 <= k && k <= max_level);
            return first + k - 1;
        }

        // 最適状態から選んだレベルを復元する。O(max_level + 1)
        int value(const std::vector<bool>& state) const {
            int k = 0;
            while (k < max_level && state[first + k]) ++k;
            return k;
        }
    };

private:
    static_assert(std::numeric_limits<Cap>::is_signed && std::numeric_limits<Cap>::is_integer);
    static_assert(std::numeric_limits<Calc>::is_signed && std::numeric_limits<Calc>::is_integer);
    static_assert(std::numeric_limits<Calc>::digits >= std::numeric_limits<Cap>::digits);
    static constexpr int source = 0, sink = 1;
    static constexpr Cap inf = std::numeric_limits<Cap>::max();

    struct edge {
        int from, to;
        Cap cap;
    };
    Calc base = 0;
    std::vector<Calc> gain; // true のスコアと false のスコアの差。先頭 2 個は両端点
    std::vector<int> ids;   // 公開変数だけに連番を振り、途中で作った補助頂点を隠す
    std::vector<edge> edges;

    int node(int v) const {
        assert(0 <= v && v < static_cast<int>(ids.size()));
        return ids[v];
    }

    int new_node(Calc weight) {
        gain.push_back(weight);
        return static_cast<int>(gain.size()) - 1;
    }

    void link(int u, int v, Cap cap) {
        assert(cap >= 0);
        if (u != v && cap) edges.push_back({u, v, cap});
    }

    // 00 を基準にした単項差分と、10 のときだけ切れる辺に分ける
    void pair_term(int u, int v, Calc a, Calc b, Calc c, Calc d) {
        base += a;
        if (u == v) {
            gain[u] += d - a;
            return;
        }
        const Calc w = (d - b) + (a - c);
        assert(w >= 0);
        gain[u] += d - b;
        gain[v] += b - a;
        link(u, v, static_cast<Cap>(w));
    }

    // 残余グラフを CSR 形式で保持する。頂点 v の辺は [begin[v], begin[v+1])、rev は逆辺の添字
    struct network {
        struct arc {
            int to, rev;
            Cap cap;
        };
        struct frame {
            int v;
            Cap limit, sent;
        };
        std::vector<int> begin, cur, level, queue;
        std::vector<arc> arcs;
        std::vector<frame> stack;

        // 次数を数えてから残余グラフを構築する。O(V + E)
        explicit network(const project_selection& p)
            : begin(p.gain.size() + 1), level(p.gain.size()), queue(p.gain.size()) {
            // 通常の辺と、単項の相殺後に残った辺だけを列挙する
            auto for_edges = [&](auto visit) {
                for (int v = 2; v < static_cast<int>(p.gain.size()); ++v) {
                    const Calc w = p.gain[v];
                    if (w > 0) visit(source, v, static_cast<Cap>(w));
                    if (w < 0) visit(v, sink, static_cast<Cap>(-w));
                }
                for (const auto& e : p.edges) visit(e.from, e.to, e.cap);
            };

            // 次数の累積和で両方向の格納位置を決め、確保は配列ごとに一度だけ行う
            for_edges([&](int u, int v, Cap) { ++begin[u + 1]; ++begin[v + 1]; });
            std::partial_sum(begin.begin(), begin.end(), begin.begin());
            arcs.resize(begin.back());
            cur = begin;
            for_edges([&](int u, int v, Cap cap) {
                int i = cur[u]++, j = cur[v]++;
                arcs[i] = {v, j, cap};
                arcs[j] = {u, i, 0};
            });
        }

        // 順方向では source から最短路を探し、逆方向では sink に届く頂点を列挙する。O(V + E)
        void bfs(bool reverse) {
            std::fill(level.begin(), level.end(), -1);
            const int start = reverse ? sink : source;
            level[start] = 0;
            queue[0] = start;

            // sink が見つかった時点で、その手前の距離までの頂点は全て発見済み
            int tail = 1;
            for (int head = 0; head < tail; ++head) {
                const int u = queue[head];
                for (int i = begin[u]; i < begin[u + 1]; ++i) {
                    const arc& e = arcs[i];
                    if (level[e.to] >= 0 || !(reverse ? arcs[e.rev].cap : e.cap)) continue;
                    level[e.to] = level[u] + 1;
                    if (!reverse && e.to == sink) return;
                    queue[tail++] = e.to;
                }
            }
        }

        // 最短路を sink から逆にたどり、Dinic 法の 1 段階分を流す。O(VE)
        Cap blocking_flow(Cap limit) {
            // 各フレームは要求量と確保済みの流量を持つ。最短距離分の深さだけ確保する
            cur = begin;
            stack.resize(level[sink] + 1);
            int top = 0;
            stack[0] = {sink, limit, 0};
            while (true) {
                frame& f = stack[top];
                const int u = f.v;
                if (u == source) f.sent = f.limit;

                // 最短路上の次の辺を探す。使い切った辺と行き止まりは同じ段階で再訪しない
                if (f.sent < f.limit) {
                    int& i = cur[u];
                    while (i < begin[u + 1]) {
                        const arc& e = arcs[i];
                        if (level[e.to] == level[u] - 1 && arcs[e.rev].cap) break;
                        ++i;
                    }
                    if (i < begin[u + 1]) {
                        const arc& e = arcs[i];
                        stack[++top] = {e.to, std::min<Cap>(arcs[e.rev].cap, f.limit - f.sent), 0};
                        continue;
                    }
                    level[u] = -1;
                }

                // 子から親へ流れた分だけ残余容量を更新し、親の探索を再開する
                if (top == 0) return f.sent;
                frame& parent = stack[--top];
                int& i = cur[parent.v];
                arc& e = arcs[arcs[i].rev];
                e.cap -= f.sent;
                arcs[i].cap += f.sent;
                parent.sent += f.sent;
                // 親の要求を満たして戻っただけなら、残った容量は次回も使える
                if (!e.cap || f.sent < f.limit) ++i;
            }
        }
    };

    optimal_range optimize(bool both) const {
        // inf に達するまでに増加路が尽きれば、最後の BFS が最小の source 側を与える
        network g(*this);
        Cap flow = 0;
        while (true) {
            g.bfs(false);
            if (g.level[sink] < 0) break;
            flow += g.blocking_flow(inf - flow);
            if (flow == inf) return {false, 0, {}, {}};
        }

        // 各頂点で高い方のスコアを選んだ値から最小カットの費用を引く
        Calc score = base;
        for (Calc w : gain) score += std::max(Calc{}, w);
        optimal_range ans{true, static_cast<Cap>(score - flow), {}, {}};
        ans.min_state.reserve(ids.size());
        for (int v : ids) ans.min_state.push_back(g.level[v] >= 0);

        // sink へ到達できない頂点全体は最大の source 側になる
        if (both) {
            g.bfs(true);
            ans.max_state.reserve(ids.size());
            for (int v : ids) ans.max_state.push_back(g.level[v] < 0);
        }
        return ans;
    }

public:
    // 初期状態で 0 から n-1 までの変数を用意する。O(n + 1)
    explicit project_selection(int n = 0) : gain(n + 2), ids(n) {
        assert(n >= 0);
        std::iota(ids.begin(), ids.end(), 2);
    }

    // 選択時のスコアをまとめて設定する。負なら選択費用。O(n + 1)
    explicit project_selection(const std::vector<Cap>& weights)
        : project_selection(static_cast<int>(weights.size())) {
        std::copy(weights.begin(), weights.end(), gain.begin() + 2);
    }

    // 選択時のスコアを持つ二値変数を追加し、番号を返す。償却 O(1)
    int add_variable(Calc score = 0) {
        ids.push_back(new_node(score));
        return static_cast<int>(ids.size()) - 1;
    }

    // 全ての状態に共通のスコアを加える。O(1)
    void add_constant_score(Calc score) { base += score; }

    // v が false なら s0、true なら s1 を加える。O(1)
    void add_score(int v, Calc s0, Calc s1) {
        base += s0;
        gain[node(v)] += s1 - s0;
    }

    // v が false なら c0、true なら c1 を引く。O(1)
    void add_costs(int v, Calc c0, Calc c1) {
        base -= c0;
        gain[node(v)] += c0 - c1;
    }

    // v が state ならスコアを加える。O(1)
    void add_gain(int v, bool state, Calc amount) {
        if (state) gain[node(v)] += amount;
        else add_score(v, amount, 0);
    }

    // v が state なら費用を引く。O(1)
    void add_cost(int v, bool state, Calc amount) {
        if (state) gain[node(v)] -= amount;
        else add_costs(v, amount, 0);
    }

    // v の状態を固定する。償却 O(1)
    void force(int v, bool state) {
        if (state) link(source, node(v), inf);
        else link(node(v), sink, inf);
    }

    // u を選ぶなら v も選ぶ。償却 O(1)
    void add_implication(int u, int v) { link(node(u), node(v), inf); }

    // u を選び v を選ばない場合に限り非負の費用を引く。償却 O(1)
    void add_soft_implication(int u, int v, Cap cost) { link(node(u), node(v), cost); }

    // u と v の状態を一致させる。償却 O(1)
    void add_equal(int u, int v) {
        add_implication(u, v);
        add_implication(v, u);
    }

    // u と v の状態が異なるとき非負の費用を引く。償却 O(1)
    void add_cost_if_different(int u, int v, Cap cost) {
        link(node(u), node(v), cost);
        link(node(v), node(u), cost);
    }

    // u と v の状態が同じとき非負の利益を加える。償却 O(1)
    void add_gain_if_same(int u, int v, Cap amount) {
        base += amount;
        add_cost_if_different(u, v, amount);
    }

    // 順に 00, 01, 10, 11 のスコアを加える。異なる変数なら a+d >= b+c が必要。償却 O(1)
    void add_pairwise_score(int u, int v, Calc a, Calc b, Calc c, Calc d) {
        pair_term(node(u), node(v), a, b, c, d);
    }

    // 順に 00, 01, 10, 11 の費用を引く。異なる変数なら a+d <= b+c が必要。償却 O(1)
    void add_pairwise_cost(int u, int v, Calc a, Calc b, Calc c, Calc d) {
        pair_term(node(u), node(v), -a, -b, -c, -d);
    }

    // 全員が state なら非負の利益を加える。空集合なら常に成立。償却 O(k + 1)
    void add_gain_if_all(const std::vector<int>& vars, bool state, Cap amount) {
        assert(amount >= 0);
        if (!amount) return;
        if (vars.empty()) {
            base += amount;
            return;
        }

        // 1 個と 2 個は補助頂点なしで直接表す
        if (vars.size() == 1) {
            add_gain(vars[0], state, amount);
        } else if (vars.size() == 2) {
            const int u = node(vars[0]), v = node(vars[1]);
            if (state) pair_term(u, v, 0, 0, 0, amount);
            else pair_term(u, v, amount, 0, 0, 0);
        } else {
            // 補助頂点に利益を与え、条件が満たされたときにだけ利益を受け取れるようにする
            if (!state) base += amount;
            const int h = new_node(state ? Calc(amount) : -Calc(amount));
            for (int v : vars) {
                if (state) link(h, node(v), inf);
                else link(node(v), h, inf);
            }
        }
    }

    // いずれかが state なら非負の費用を引く。空集合なら費用なし。償却 O(k + 1)
    void add_cost_if_any(const std::vector<int>& vars, bool state, Cap cost) {
        assert(cost >= 0);
        if (vars.empty()) return;
        base -= cost;
        add_gain_if_all(vars, !state, cost);
    }

    // 選択数 k の費用 cost[k] を引く。差分は単調非増加、b は差分が変わる点の数。償却 O(1 + n(1 + b))
    void add_count_cost(const std::vector<int>& vars, const std::vector<Cap>& cost) {
        const int n = static_cast<int>(vars.size());
        assert(cost.size() == vars.size() + 1);
        base -= cost[0];
        if (!n) return;

        // 最後の傾きは各変数の単項費用とし、傾きが減る各点 i で w * min(k, i) を加える
        Calc slope = Calc(cost[n]) - cost[n - 1];
        for (int v : vars) gain[node(v)] -= slope;
        for (int i = n - 1; i >= 1; --i) {
            const Calc prev = Calc(cost[i]) - cost[i - 1];
            const Calc w = prev - slope;
            assert(w >= 0);
            if (w > 0) {
                // 補助頂点を選ぶと i*w、選ばないと選択済みの各変数から w ずつ支払う
                const int h = new_node(-i * w);
                for (int v : vars) link(node(v), h, static_cast<Cap>(w));
            }
            slope = prev;
        }
    }

    // レベル別スコアを持つ変数を追加し、閾値へのアクセスを返す。償却 O(score.size())
    levels add_levels(const std::vector<Cap>& score) {
        assert(!score.empty());
        const levels x{static_cast<int>(ids.size()), static_cast<int>(score.size()) - 1};
        base += score[0];

        // 上位の閾値を選ぶなら下位も必須とし、差分の和を元のスコアに一致させる
        for (int k = 1; k <= x.max_level; ++k) {
            add_variable(Calc(score[k]) - score[k - 1]);
            if (k >= 2) add_implication(x[k], x[k - 1]);
        }
        return x;
    }

    // 最大スコアと、最適解の中で true の集合が最小の解を返す。O(V + E + V²E)
    result solve() const {
        auto a = optimize(false);
        return {a.feasible, a.max_score, std::move(a.min_state)};
    }

    // 最大スコアと、最適解の中で true の集合が最小・最大の両方の解を返す。O(V + E + V²E)
    optimal_range solve_range() const { return optimize(true); }
};

template<class Cap>
struct maximum_weight_closure_result {
    Cap maximum_weight;
    std::vector<bool> selected;
};

// (u,v) は u を選ぶなら v も選ぶ依存関係。負の重みや閉路も許す。O(V + E + V²E)
template<class Cap = long long, class Calc = long long>
maximum_weight_closure_result<Cap> maximum_weight_closure(
    const std::vector<Cap>& weight, const std::vector<std::pair<int, int>>& implications) {
    project_selection<Cap, Calc> ps(weight);
    for (auto [u, v] : implications) ps.add_implication(u, v);
    auto a = ps.solve();
    assert(a.feasible);
    return {a.max_score, std::move(a.state)};
}

template<class Cap>
struct binary_pairwise_cost {
    int u, v;
    Cap cost00, cost01, cost10, cost11;
};

template<class Cap>
struct minimum_binary_labeling_result {
    Cap minimum_cost;
    std::vector<bool> state;
};

// 頂点別の費用と劣モジュラな二変数費用の和を最小化する。O(V + E + V²E)
template<class Cap = long long, class Calc = long long>
minimum_binary_labeling_result<Cap> minimum_binary_labeling(
    const std::vector<std::array<Cap, 2>>& unary_cost,
    const std::vector<binary_pairwise_cost<Cap>>& pairwise_cost) {
    const int n = static_cast<int>(unary_cost.size());
    project_selection<Cap, Calc> ps(n);
    for (int v = 0; v < n; ++v) ps.add_costs(v, unary_cost[v][0], unary_cost[v][1]);
    for (const auto& [u, v, a, b, c, d] : pairwise_cost) ps.add_pairwise_cost(u, v, a, b, c, d);
    auto ans = ps.solve();
    assert(ans.feasible);
    return {static_cast<Cap>(-Calc(ans.max_score)), std::move(ans.state)};
}

struct monotone_level_implication {
    int from, from_level, to, to_level;
};

template<class Cap>
struct maximum_score_monotone_levels_result {
    Cap maximum_score;
    std::vector<int> level;
};

// score[i][k] は項目 i のレベル k の得点。条件は「u が a 以上なら v も b 以上」。O(n + V + E + V²E)
template<class Cap = long long, class Calc = long long>
maximum_score_monotone_levels_result<Cap> maximum_score_monotone_levels(
    const std::vector<std::vector<Cap>>& score,
    const std::vector<monotone_level_implication>& implications) {
    // 各項目について、レベル 1 以上から最大レベル以上までの閾値を登録する
    project_selection<Cap, Calc> ps;
    std::vector<typename project_selection<Cap, Calc>::levels> items;
    items.reserve(score.size());
    for (const auto& row : score) items.push_back(ps.add_levels(row));
    for (auto [u, a, v, b] : implications) {
        assert(0 <= u && u < static_cast<int>(items.size()));
        assert(0 <= v && v < static_cast<int>(items.size()));
        ps.add_implication(items[u][a], items[v][b]);
    }

    // 各項目について成立した閾値の数が最適なレベルになる
    auto ans = ps.solve();
    assert(ans.feasible);
    std::vector<int> level;
    level.reserve(items.size());
    for (auto x : items) level.push_back(x.value(ans.state));
    return {ans.max_score, std::move(level)};
}

template<class Cap>
struct maximum_weight_bipartite_independent_set_result {
    Cap maximum_weight;
    std::vector<bool> left_selected, right_selected;
};

// 二部グラフの辺の両端を同時に選ばずに重みを最大化する。O(V + E + V²E)
template<class Cap = long long, class Calc = long long>
maximum_weight_bipartite_independent_set_result<Cap> maximum_weight_bipartite_independent_set(
    const std::vector<Cap>& left_weight, const std::vector<Cap>& right_weight,
    const std::vector<std::pair<int, int>>& conflicts) {
    const int l = static_cast<int>(left_weight.size()), r = static_cast<int>(right_weight.size());
    project_selection<Cap, Calc> ps(l + r);

    // 左は true、右は false が選択を表す。両端の同時選択を左から右への含意で禁止する
    for (int i = 0; i < l; ++i) ps.add_score(i, 0, left_weight[i]);
    for (int j = 0; j < r; ++j) ps.add_score(l + j, right_weight[j], 0);
    for (auto [i, j] : conflicts) {
        assert(0 <= i && i < l && 0 <= j && j < r);
        ps.add_implication(i, l + j);
    }

    // 右側だけを反転し、左右をそれぞれ 0 始まりの配列で返す
    auto ans = ps.solve();
    assert(ans.feasible);
    std::vector<bool> right(ans.state.begin() + l, ans.state.end());
    right.flip();
    ans.state.resize(l);
    return {ans.max_score, std::move(ans.state), std::move(right)};
}

template<class Cap>
struct minimum_weight_bipartite_vertex_cover_result {
    Cap minimum_weight;
    std::vector<bool> left_in_cover, right_in_cover;
};

// 二部グラフの全辺を少なくとも一方の端点で覆い、重みを最小化する。O(V + E + V²E)
template<class Cap = long long, class Calc = long long>
minimum_weight_bipartite_vertex_cover_result<Cap> minimum_weight_bipartite_vertex_cover(
    const std::vector<Cap>& left_weight, const std::vector<Cap>& right_weight,
    const std::vector<std::pair<int, int>>& edges) {
    // 独立集合の補集合は頂点被覆になる。重みに負の値があっても同じ関係が成り立つ
    auto a = maximum_weight_bipartite_independent_set<Cap, Calc>(left_weight, right_weight, edges);
    a.left_selected.flip();
    a.right_selected.flip();
    Calc total = std::accumulate(left_weight.begin(), left_weight.end(), Calc{});
    total = std::accumulate(right_weight.begin(), right_weight.end(), total);
    return {static_cast<Cap>(total - a.maximum_weight),
            std::move(a.left_selected), std::move(a.right_selected)};
}

#if __INCLUDE_LEVEL__ == 0
#include <source_location>

// 最適化ビルドでも比較結果を検査する。O(1)
void check(bool ok, std::source_location location = std::source_location::current()) {
    if (!ok) {
        std::cerr << "test failed at line " << location.line() << '\n';
        std::abort();
    }
}

bool test_mask_bit(int mask, int vertex) {
    return ((mask >> vertex) & 1) != 0;
}

void test_basic_project_selection() {
    {
        project_selection<long long> ps(2);
        ps.add_gain(0, true, 10);
        ps.add_cost(1, true, 3);
        ps.add_implication(0, 1);
        const auto answer = ps.solve();
        check(answer.feasible);
        check(answer.max_score == 7);
        check(answer.state == std::vector<bool>({true, true}));
    }
    {
        project_selection<long long> ps(1);
        ps.force(0, true);
        ps.force(0, false);
        const auto answer = ps.solve();
        check(!answer.feasible);
        check(answer.state.empty());
    }
    {
        project_selection<long long> ps(0);
        ps.add_gain_if_all({}, true, 7);
        ps.add_cost_if_any({}, true, 5);
        const auto answer = ps.solve();
        check(answer.feasible);
        check(answer.max_score == 7);
        check(answer.state.empty());
    }
    {
        constexpr long long large = 6'000'000'000'000'000'000LL;
        project_selection<long long, __int128_t> ps(2);
        ps.add_pairwise_score(0, 1, large, large, large, large);
        const auto answer = ps.solve();
        check(answer.feasible);
        check(answer.max_score == large);
    }
}

void test_random_project_selection() {
    std::mt19937 rng(1'234'567U);
    auto random_int = [&](int lower, int upper) {
        return std::uniform_int_distribution<int>(lower, upper)(rng);
    };

    for (int trial = 0; trial < 1'500; ++trial) {
        // 各マスクの得点と実行可能性を素朴に管理する
        const int n = random_int(1, 7);
        const int assignment_count = 1 << n;
        project_selection<long long> ps(n);
        std::vector<long long> score_by_mask(assignment_count);
        std::vector<unsigned char> valid(assignment_count, 1);

        auto add_to_scores = [&](const auto& value) {
            for (int mask = 0; mask < assignment_count; ++mask) {
                score_by_mask[mask] += value(mask);
            }
        };
        auto restrict_assignments = [&](const auto& predicate) {
            for (int mask = 0; mask < assignment_count; ++mask) {
                if (!predicate(mask)) valid[mask] = 0;
            }
        };

        // 定数項、単項のスコアと費用
        const long long constant_score = random_int(-5, 5);
        ps.add_constant_score(constant_score);
        add_to_scores([&](int) { return constant_score; });

        for (int v = 0; v < n; ++v) {
            const long long score0 = random_int(-6, 6);
            const long long score1 = random_int(-6, 6);
            ps.add_score(v, score0, score1);
            add_to_scores([&](int mask) {
                return test_mask_bit(mask, v) ? score1 : score0;
            });

            const bool gain_state = random_int(0, 1) != 0;
            const long long gain = random_int(0, 5);
            ps.add_gain(v, gain_state, gain);
            add_to_scores([&](int mask) {
                return test_mask_bit(mask, v) == gain_state ? gain : 0LL;
            });

            const bool cost_state = random_int(0, 1) != 0;
            const long long cost = random_int(0, 5);
            ps.add_cost(v, cost_state, cost);
            add_to_scores([&](int mask) {
                return test_mask_bit(mask, v) == cost_state ? -cost : 0LL;
            });

            const long long cost0 = random_int(-4, 4);
            const long long cost1 = random_int(-4, 4);
            ps.add_costs(v, cost0, cost1);
            add_to_scores([&](int mask) {
                return -(test_mask_bit(mask, v) ? cost1 : cost0);
            });
        }

        // 二変数の相互作用と含意・同値制約
        if (n >= 2) {
            for (int repeat = 0; repeat < 3; ++repeat) {
                const int u = random_int(0, n - 1);
                int v = random_int(0, n - 2);
                if (v >= u) ++v;

                const long long soft_cost = random_int(0, 5);
                ps.add_soft_implication(u, v, soft_cost);
                add_to_scores([&](int mask) {
                    return test_mask_bit(mask, u) && !test_mask_bit(mask, v)
                        ? -soft_cost
                        : 0LL;
                });

                const long long different_cost = random_int(0, 5);
                ps.add_cost_if_different(u, v, different_cost);
                add_to_scores([&](int mask) {
                    return test_mask_bit(mask, u) != test_mask_bit(mask, v)
                        ? -different_cost
                        : 0LL;
                });

                const long long same_gain = random_int(0, 5);
                ps.add_gain_if_same(u, v, same_gain);
                add_to_scores([&](int mask) {
                    return test_mask_bit(mask, u) == test_mask_bit(mask, v)
                        ? same_gain
                        : 0LL;
                });

                const long long score00 = random_int(-5, 5);
                const long long score01 = random_int(-5, 5);
                const long long score11 = random_int(-5, 5);
                const long long score_margin = random_int(0, 5);
                const long long score10 =
                    score00 + score11 - score01 - score_margin;
                ps.add_pairwise_score(u, v, score00, score01, score10, score11);
                add_to_scores([&](int mask) {
                    const int index =
                        (test_mask_bit(mask, u) ? 2 : 0) +
                        (test_mask_bit(mask, v) ? 1 : 0);
                    const std::array<long long, 4> values{
                        score00, score01, score10, score11};
                    return values[index];
                });

                const long long cost00 = random_int(-5, 5);
                const long long cost01 = random_int(-5, 5);
                const long long cost11 = random_int(-5, 5);
                const long long cost_margin = random_int(0, 5);
                const long long cost10 =
                    cost00 + cost11 - cost01 + cost_margin;
                ps.add_pairwise_cost(u, v, cost00, cost01, cost10, cost11);
                add_to_scores([&](int mask) {
                    const int index =
                        (test_mask_bit(mask, u) ? 2 : 0) +
                        (test_mask_bit(mask, v) ? 1 : 0);
                    const std::array<long long, 4> values{
                        cost00, cost01, cost10, cost11};
                    return -values[index];
                });
            }

            const int implication_from = random_int(0, n - 1);
            int implication_to = random_int(0, n - 2);
            if (implication_to >= implication_from) ++implication_to;
            ps.add_implication(implication_from, implication_to);
            restrict_assignments([&](int mask) {
                return !test_mask_bit(mask, implication_from) ||
                    test_mask_bit(mask, implication_to);
            });

            if (random_int(0, 2) == 0) {
                ps.add_equal(implication_from, implication_to);
                restrict_assignments([&](int mask) {
                    return test_mask_bit(mask, implication_from) ==
                        test_mask_bit(mask, implication_to);
                });
            }
        }

        // 全員条件、いずれかの条件、矛盾することもある固定条件
        std::vector<int> group(n);
        std::iota(group.begin(), group.end(), 0);
        std::shuffle(group.begin(), group.end(), rng);
        group.resize(random_int(0, n));
        const bool group_state = random_int(0, 1) != 0;
        const long long group_gain = random_int(0, 6);
        const long long group_cost = random_int(0, 6);
        ps.add_gain_if_all(group, group_state, group_gain);
        ps.add_cost_if_any(group, group_state, group_cost);
        add_to_scores([&](int mask) {
            bool all = true;
            bool any = false;
            for (int v : group) {
                const bool matches = test_mask_bit(mask, v) == group_state;
                all = all && matches;
                any = any || matches;
            }
            return (all ? group_gain : 0LL) - (any ? group_cost : 0LL);
        });

        if (random_int(0, 3) == 0) {
            const int forced_vertex = random_int(0, n - 1);
            const bool forced_state = random_int(0, 1) != 0;
            ps.force(forced_vertex, forced_state);
            restrict_assignments([&](int mask) {
                return test_mask_bit(mask, forced_vertex) == forced_state;
            });
            if (random_int(0, 9) == 0) {
                ps.force(forced_vertex, !forced_state);
                restrict_assignments([&](int mask) {
                    return test_mask_bit(mask, forced_vertex) != forced_state;
                });
            }
        }

        // 全状態を列挙し、最適値と復元した割当の両方を確認する
        bool has_valid = false;
        long long best_score = std::numeric_limits<long long>::lowest();
        for (int mask = 0; mask < assignment_count; ++mask) {
            if (valid[mask] == 0) continue;
            has_valid = true;
            best_score = std::max(best_score, score_by_mask[mask]);
        }

        const auto answer = ps.solve();
        check(answer.feasible == has_valid);
        if (!has_valid) continue;
        check(answer.max_score == best_score);
        int answer_mask = 0;
        for (int v = 0; v < n; ++v) {
            if (answer.state[v]) answer_mask |= 1 << v;
        }
        check(valid[answer_mask] != 0);
        check(score_by_mask[answer_mask] == best_score);
    }
}

void test_random_maximum_weight_closure() {
    std::mt19937 rng(2'345'678U);
    auto random_int = [&](int lower, int upper) {
        return std::uniform_int_distribution<int>(lower, upper)(rng);
    };

    for (int trial = 0; trial < 800; ++trial) {
        const int n = random_int(0, 8);
        std::vector<long long> weight(n);
        for (long long& value : weight) value = random_int(-10, 10);
        std::vector<std::pair<int, int>> implications;
        for (int from = 0; from < n; ++from) {
            for (int to = 0; to < n; ++to) {
                if (from != to && random_int(0, 7) == 0) {
                    implications.push_back({from, to});
                }
            }
        }

        // 全候補の目的値を元の定義から計算する
        long long expected = std::numeric_limits<long long>::lowest();
        const int assignment_count = 1 << n;
        for (int mask = 0; mask < assignment_count; ++mask) {
            bool valid = true;
            for (const auto& [from, to] : implications) {
                if (test_mask_bit(mask, from) && !test_mask_bit(mask, to)) valid = false;
            }
            if (!valid) continue;
            long long current = 0;
            for (int v = 0; v < n; ++v) {
                if (test_mask_bit(mask, v)) current += weight[v];
            }
            expected = std::max(expected, current);
        }

        // 復元した解が制約を満たし、最適値を達成することを確認する
        const auto answer = maximum_weight_closure(weight, implications);
        check(answer.maximum_weight == expected);
        long long actual = 0;
        for (int v = 0; v < n; ++v) {
            if (answer.selected[v]) actual += weight[v];
        }
        for (const auto& [from, to] : implications) {
            check(!answer.selected[from] || answer.selected[to]);
        }
        check(actual == expected);
    }
}

void test_random_binary_labeling() {
    std::mt19937 rng(3'456'789U);
    auto random_int = [&](int lower, int upper) {
        return std::uniform_int_distribution<int>(lower, upper)(rng);
    };

    for (int trial = 0; trial < 1'000; ++trial) {
        const int n = random_int(1, 7);
        std::vector<std::array<long long, 2>> unary_cost(n);
        for (auto& cost : unary_cost) {
            cost[0] = random_int(-6, 6);
            cost[1] = random_int(-6, 6);
        }

        std::vector<binary_pairwise_cost<long long>> pairwise_cost;
        const int term_count = random_int(0, 10);
        for (int term_index = 0; term_index < term_count && n >= 2; ++term_index) {
            const int u = random_int(0, n - 1);
            int v = random_int(0, n - 2);
            if (v >= u) ++v;
            const long long cost00 = random_int(-5, 5);
            const long long cost01 = random_int(-5, 5);
            const long long cost11 = random_int(-5, 5);
            const long long margin = random_int(0, 6);
            const long long cost10 = cost00 + cost11 - cost01 + margin;
            pairwise_cost.push_back({u, v, cost00, cost01, cost10, cost11});
        }

        // 全候補の目的値を元の定義から計算する
        long long expected = std::numeric_limits<long long>::max();
        const int assignment_count = 1 << n;
        for (int mask = 0; mask < assignment_count; ++mask) {
            long long current = 0;
            for (int v = 0; v < n; ++v) {
                current += unary_cost[v][test_mask_bit(mask, v) ? 1 : 0];
            }
            for (const auto& term : pairwise_cost) {
                const int index =
                    (test_mask_bit(mask, term.u) ? 2 : 0) +
                    (test_mask_bit(mask, term.v) ? 1 : 0);
                const std::array<long long, 4> values{
                    term.cost00, term.cost01, term.cost10, term.cost11};
                current += values[index];
            }
            if (current < expected) {
                expected = current;
            }
        }

        // 復元した解を評価し直す
        const auto answer = minimum_binary_labeling(unary_cost, pairwise_cost);
        check(answer.minimum_cost == expected);
        long long actual = 0;
        for (int v = 0; v < n; ++v) {
            actual += unary_cost[v][answer.state[v] ? 1 : 0];
        }
        for (const auto& term : pairwise_cost) {
            const int index =
                (answer.state[term.u] ? 2 : 0) +
                (answer.state[term.v] ? 1 : 0);
            const std::array<long long, 4> values{
                term.cost00, term.cost01, term.cost10, term.cost11};
            actual += values[index];
        }
        check(actual == expected);
    }
}

void test_random_monotone_levels() {
    std::mt19937 rng(4'567'890U);
    auto random_int = [&](int lower, int upper) {
        return std::uniform_int_distribution<int>(lower, upper)(rng);
    };

    for (int trial = 0; trial < 700; ++trial) {
        const int n = random_int(1, 4);
        std::vector<std::vector<long long>> score(n);
        std::vector<int> items_with_threshold;
        for (int item = 0; item < n; ++item) {
            const int maximum_level = random_int(0, 3);
            score[item].resize(maximum_level + 1);
            for (long long& value : score[item]) value = random_int(-8, 8);
            if (maximum_level >= 1) items_with_threshold.push_back(item);
        }

        std::vector<monotone_level_implication> implications;
        if (!items_with_threshold.empty()) {
            const int implication_count = random_int(0, 7);
            for (int i = 0; i < implication_count; ++i) {
                const int from = items_with_threshold[
                    random_int(0, static_cast<int>(items_with_threshold.size()) - 1)];
                const int to = items_with_threshold[
                    random_int(0, static_cast<int>(items_with_threshold.size()) - 1)];
                implications.push_back({
                    from,
                    random_int(1, static_cast<int>(score[from].size()) - 1),
                    to,
                    random_int(1, static_cast<int>(score[to].size()) - 1)});
            }
        }

        int assignment_count = 1;
        for (const auto& values : score) {
            assignment_count *= static_cast<int>(values.size());
        }
        // 全候補の目的値を元の定義から計算する
        long long expected = std::numeric_limits<long long>::lowest();
        std::vector<int> level(n);
        for (int code = 0; code < assignment_count; ++code) {
            int remaining = code;
            for (int item = 0; item < n; ++item) {
                const int level_count = static_cast<int>(score[item].size());
                level[item] = remaining % level_count;
                remaining /= level_count;
            }
            bool valid = true;
            for (const auto& implication : implications) {
                if (level[implication.from] >= implication.from_level &&
                    level[implication.to] < implication.to_level) {
                    valid = false;
                }
            }
            if (!valid) continue;
            long long current = 0;
            for (int item = 0; item < n; ++item) current += score[item][level[item]];
            expected = std::max(expected, current);
        }

        // 復元した解が制約を満たし、最適値を達成することを確認する
        const auto answer = maximum_score_monotone_levels(score, implications);
        check(answer.maximum_score == expected);
        long long actual = 0;
        for (int item = 0; item < n; ++item) actual += score[item][answer.level[item]];
        for (const auto& implication : implications) {
            check(answer.level[implication.from] < implication.from_level ||
                answer.level[implication.to] >= implication.to_level);
        }
        check(actual == expected);
    }
}

void test_random_bipartite_solvers() {
    std::mt19937 rng(5'678'901U);
    auto random_int = [&](int lower, int upper) {
        return std::uniform_int_distribution<int>(lower, upper)(rng);
    };

    for (int trial = 0; trial < 800; ++trial) {
        const int left_size = random_int(0, 4);
        const int right_size = random_int(0, 4);
        const int total_size = left_size + right_size;
        std::vector<long long> left_weight(left_size);
        std::vector<long long> right_weight(right_size);
        for (long long& value : left_weight) value = random_int(-5, 10);
        for (long long& value : right_weight) value = random_int(-5, 10);
        std::vector<std::pair<int, int>> edges;
        for (int left = 0; left < left_size; ++left) {
            for (int right = 0; right < right_size; ++right) {
                if (random_int(0, 2) == 0) edges.push_back({left, right});
            }
        }

        // 左右を合わせた全部分集合に対して被覆と独立性をそれぞれ判定する
        long long expected_cover = std::numeric_limits<long long>::max();
        long long expected_independent = std::numeric_limits<long long>::lowest();
        const int assignment_count = 1 << total_size;
        for (int mask = 0; mask < assignment_count; ++mask) {
            bool is_cover = true;
            bool is_independent = true;
            for (const auto& [left, right] : edges) {
                const bool left_selected = test_mask_bit(mask, left);
                const bool right_selected = test_mask_bit(mask, left_size + right);
                if (!left_selected && !right_selected) is_cover = false;
                if (left_selected && right_selected) is_independent = false;
            }
            long long weight_sum = 0;
            for (int left = 0; left < left_size; ++left) {
                if (test_mask_bit(mask, left)) weight_sum += left_weight[left];
            }
            for (int right = 0; right < right_size; ++right) {
                if (test_mask_bit(mask, left_size + right)) weight_sum += right_weight[right];
            }
            if (is_cover) expected_cover = std::min(expected_cover, weight_sum);
            if (is_independent) expected_independent = std::max(expected_independent, weight_sum);
        }

        // 被覆と独立集合の両方を別々に再評価する
        const auto cover = minimum_weight_bipartite_vertex_cover(
            left_weight, right_weight, edges);
        check(cover.minimum_weight == expected_cover);
        long long actual_cover = 0;
        for (int left = 0; left < left_size; ++left) {
            if (cover.left_in_cover[left]) actual_cover += left_weight[left];
        }
        for (int right = 0; right < right_size; ++right) {
            if (cover.right_in_cover[right]) actual_cover += right_weight[right];
        }
        for (const auto& [left, right] : edges) {
            check(cover.left_in_cover[left] || cover.right_in_cover[right]);
        }
        check(actual_cover == expected_cover);

        const auto independent = maximum_weight_bipartite_independent_set(
            left_weight, right_weight, edges);
        check(independent.maximum_weight == expected_independent);
        long long actual_independent = 0;
        for (int left = 0; left < left_size; ++left) {
            if (independent.left_selected[left]) actual_independent += left_weight[left];
        }
        for (int right = 0; right < right_size; ++right) {
            if (independent.right_selected[right]) actual_independent += right_weight[right];
        }
        for (const auto& [left, right] : edges) {
            check(!independent.left_selected[left] || !independent.right_selected[right]);
        }
        check(actual_independent == expected_independent);
    }
}

// 素朴解で得た全ての最適解について、共通部分と和集合が両端の解に一致するかを調べる
template<class Cap, class Calc>
void check_optima(const project_selection<Cap, Calc>& ps, int n, long long best, int lo, int hi) {
    const auto a = ps.solve();
    const auto r = ps.solve_range();
    check(a.feasible == (hi >= 0) && r.feasible == a.feasible);
    if (hi < 0) {
        check(a.state.empty() && r.min_state.empty() && r.max_state.empty());
        return;
    }

    // 補助頂点は含めず、すべての公開変数だけが返る
    check(a.max_score == best && r.max_score == best);
    check(a.state == r.min_state && static_cast<int>(a.state.size()) == n);
    check(static_cast<int>(r.max_state.size()) == n);
    for (int v = 0; v < n; ++v) {
        check(r.min_state[v] == test_mask_bit(lo, v));
        check(r.max_state[v] == test_mask_bit(hi, v));
    }
}

void test_boundaries() {
    // 同点で連動する変数。二度解いても同じであり、後から固定を追加できる
    project_selection ps(std::vector<long long>{7, -7, 2, -3});
    ps.add_implication(0, 1);
    check_optima(ps, 4, 2, 4, 7);
    ps.force(0, true);
    check_optima(ps, 4, 2, 7, 7);
    ps.force(1, false);
    check_optima(ps, 4, 0, -1, -1);

    // 空集合、レベル 0 のみ、同じ変数を二度指定した項、自己含意
    project_selection<> empty;
    auto z = empty.add_levels({4});
    empty.add_count_cost({}, {-2});
    check_optima(empty, 0, 6, 0, 0);
    check(z.value(empty.solve().state) == 0);
    int i = empty.add_variable();
    empty.add_pairwise_cost(i, i, 3, -99, -99, 1);
    empty.add_pairwise_score(i, i, 0, 99, 99, 1);
    empty.add_implication(i, i);
    empty.add_equal(i, i);
    empty.add_gain_if_all({i, i}, true, 2);
    check_optima(empty, 1, 8, 1, 1);

    // 相殺前の容量の総和が int に収まらない場合。最大流が上限に近い場合も確認する
    const int near = std::numeric_limits<int>::max() - 1;
    project_selection<int> wide(2);
    wide.add_gain(0, true, near);
    wide.add_cost(1, true, near);
    wide.add_implication(0, 1);
    check_optima(wide, 2, 0, 0, 3);
    wide.force(0, true);
    wide.force(1, false);
    check_optima(wide, 2, 0, -1, -1);

    // 補助頂点を作った後から通常の変数と多段階項目を登録しても公開番号は連続する
    project_selection<> mix(3);
    mix.add_cost_if_any({0, 1, 2}, true, 3);
    auto x = mix.add_levels({0, 2, 8});
    int facility = mix.add_variable(-4);
    check(x[1] == 3 && x[2] == 4 && facility == 5);
    mix.add_implication(x[2], facility);
    mix.add_count_cost({0, 1, 2}, {0, 4, 7, 7});
    check_optima(mix, 6, 4, 56, 56);
    check(x.value(mix.solve().state) == 2);

    // 一つの変数に複数の符号付き単項項を与え、全て相殺する
    project_selection<int, __int128_t> offset(2);
    for (int j = 0; j < 100; ++j) {
        offset.add_cost(0, true, near);
        offset.add_gain(1, false, -near);
    }
    for (int j = 0; j < 100; ++j) {
        offset.add_gain(0, true, near);
        offset.add_cost(1, false, -near);
    }
    check_optima(offset, 2, 0, 0, 3);
}

void test_random_combined() {
    std::mt19937 rng(912348U);
    auto random_int = [&](int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); };
    for (int trial = 0; trial < 6000; ++trial) {
        // 変数の追加順と内部の補助頂点の順が異なる問題を作る
        const int n = random_int(1, 5), m = random_int(0, 3);
        std::vector<int> weights(n);
        for (int& w : weights) w = random_int(-5, 5);
        project_selection<int> ps(weights);
        const int bonus = random_int(0, 3);
        std::vector<int> vars(n);
        std::iota(vars.begin(), vars.end(), 0);
        ps.add_gain_if_all(vars, false, bonus);

        std::vector<int> scores(m + 1);
        for (int& w : scores) w = random_int(-6, 6);
        const auto level = ps.add_levels(scores);
        const int facility = ps.add_variable(-2);
        if (m) ps.add_implication(level[m], facility);
        const int dim = n + m + 1;
        const int size = 1 << dim;
        std::vector<int> value(size);
        std::vector<bool> ok(size, true);

        // 閾値ではなく実際のレベルと元のスコア表で全割当を評価する
        for (int mask = 0; mask < size; ++mask) {
            int k = 0;
            while (k < m && test_mask_bit(mask, n + k)) ++k;
            for (int j = k; j < m; ++j) {
                if (test_mask_bit(mask, n + j)) ok[mask] = false;
            }
            const bool built = test_mask_bit(mask, facility);
            if (m && k == m && !built) ok[mask] = false;
            value[mask] = scores[k] - (built ? 2 : 0);
            if (!(mask & ((1 << n) - 1))) value[mask] += bonus;
            for (int i = 0; i < n; ++i) if (test_mask_bit(mask, i)) value[mask] += weights[i];
        }

        // 負の費用、傾きが変化しない区間、複数の折れ点、空集合を含む凹な費用表
        for (int group = 0; group < 3; ++group) {
            std::vector<int> subset;
            for (int i = 0; i < dim; ++i) if (random_int(0, 1)) subset.push_back(i);
            std::vector<int> cost{random_int(-3, 3)};
            int slope = random_int(-1, 6);
            for (std::size_t i = 0; i < subset.size(); ++i) {
                cost.push_back(cost.back() + slope);
                slope -= random_int(0, 2);
            }
            ps.add_count_cost(subset, cost);
            for (int mask = 0; mask < size; ++mask) {
                int count = 0;
                for (int v : subset) count += test_mask_bit(mask, v);
                value[mask] -= cost[count];
            }
        }

        // 有向のペナルティ、ハード制約、閉路や多重辺を混ぜる
        for (int j = 0; j < 12; ++j) {
            int u = random_int(0, dim - 1), v = random_int(0, dim - 1);
            int cost = random_int(-1, 4);
            if (cost == -1) ps.add_implication(u, v);
            else ps.add_soft_implication(u, v, cost);
            for (int mask = 0; mask < size; ++mask) {
                if (!test_mask_bit(mask, u) || test_mask_bit(mask, v)) continue;
                if (cost == -1) ok[mask] = false;
                else value[mask] -= cost;
            }
        }

        // 1 回解いた後、固定を追加して再度解く。実行不能と同点の解を含む
        for (int step = 0; step < 2; ++step) {
            int best = INT_MIN, lo = -1, hi = -1;
            for (int mask = 0; mask < size; ++mask) {
                if (!ok[mask]) continue;
                if (value[mask] > best) {
                    best = value[mask];
                    lo = hi = mask;
                } else if (value[mask] == best) {
                    lo &= mask;
                    hi |= mask;
                }
            }
            check_optima(ps, dim, best, lo, hi);
            if (step == 0) {
                ps.force(0, true);
                ps.force(facility, false);
                for (int mask = 0; mask < size; ++mask) {
                    if (!test_mask_bit(mask, 0) || test_mask_bit(mask, facility)) ok[mask] = false;
                }
            }
        }
    }
}

void test_long_chain() {
    // 最大流を実際に流す必要がある長い依存列
    constexpr int n = 200000;
    project_selection<> ps(n);
    ps.add_score(0, 0, 2);
    ps.add_score(n - 1, 0, -1);
    for (int v = 1; v < n; ++v) ps.add_implication(v - 1, v);
    const auto a = ps.solve_range();
    check(a.feasible && a.max_score == 1 && a.min_state == a.max_state);
    check(std::count(a.min_state.begin(), a.min_state.end(), true) == n);
}

int main() {
    // 境界条件と複合モデル、深い依存列
    test_boundaries();
    test_random_combined();
    test_long_chain();

    // 基本操作と各用途別ソルバーの全探索比較
    test_basic_project_selection();
    test_random_project_selection();
    test_random_maximum_weight_closure();
    test_random_binary_labeling();
    test_random_monotone_levels();
    test_random_bipartite_solvers();
    std::cout << "project_selection: all tests passed\n";
}

#endif
