/*
 * difference_constraints<T> : 差分制約系（牛ゲー）の実行可能性、上下限、達成解を求める。
 * 変数番号は 0..n-1。2変数の引数 (u, v) は常に x[v] - x[u]、1変数 (v) は x[v] を指す。
 *
 *   difference_constraints dc(n);  // n >= 3 の例。方式を指定するなら dc(n, dc_method::floyd_warshall)
 *   dc.add_equal(0, 0);              // x[0] = 0
 *   dc.add_bounds(0, 1, 2, 5);      // 2 <= x[1] - x[0] <= 5
 *   dc.add_lower(1, 2, 3);          // x[2] >= x[1] + 3
 *   auto r = dc.bounds(2);          // r.feasible, r.lower = 5, r.upper = nullopt
 *   auto a = dc.minimum_solution(2); // a.state が finite なら a.value が最小値、a.values が達成解
 *
 * 制約は追加時に記録し、判定・問い合わせの時点で解く。矛盾、非有界、有限はそれぞれ
 * status::infeasible, status::unbounded, status::finite。解の配列には元の n 変数だけを含む。
 * V = n+1（定数0を含む）、E = 内部辺数、F = 実行可能性判定の時間。判定済みなら F = O(1)。
 *   spfa              : 既定。追加辺の違反から FIFO 順に伝播。最悪 O(V+VE)
 *   bellman_ford      : 全辺走査。O(V+VE)
 *   scc_bellman_ford  : 強連結成分ごとに緩和。O(V+E+Σ |V_c| |E_c|)、E_c は成分内の辺
 *   floyd_warshall    : 初回 O(V^3+E)、追加 k 辺が V 未満なら O(k V^2)、V 以上なら再構築
 *
 * Q = 判定後に片側の限界値を求める時間。疎グラフ3方式では上限・下限ごとに直近の基準 u
 * からの探索を保存。辺を変えず同じ基準で q 回調べると合計 O(V+E log(E+2)+q)、確定済みなら O(1)。
 * 1変数の問い合わせの基準は定数0。例えば全変数の bounds(i) は正逆各1回の探索で足りる。
 * Floyd 版は Q = O(1)。空間は疎グラフ O(V+E)、Floyd 版 O(V^2+E)（巻き戻し用の辺を含む）。
 * 巻き戻しで判定済みの辺を消すと、次の問い合わせで再計算する。任意の辺の削除には対応しない。
 * T は重み・距離・解の型。整数は int 以上の幅で、途中の計算もすべて収まる型を選ぶ。
 * 辺の符号反転、閉路を通る候補の和、負閉路検出までの反復、簡約距離、解の平行移動も含む。
 * 桁あふれはサポート対象外。NDEBUG 未定義時は算術演算を assert で検査する。
 * long long の範囲を超え得る場合は difference_constraints<__int128_t> を使う。
 * 浮動小数点は許容誤差なしで比較する。誤差で判定が変わり得るため、小数は可能なら整数化する。
 */
#pragma once
#include <bits/stdc++.h>

enum class dc_method { spfa, bellman_ford, scc_bellman_ford, floyd_warshall };

template<class T = long long>
class difference_constraints {
    static_assert(std::numeric_limits<T>::is_signed);
    static_assert(!std::numeric_limits<T>::is_integer || sizeof(T) >= sizeof(int));

public:
    enum class status { infeasible, unbounded, finite };

    struct bound_result {
        status state = status::infeasible;
        T value{};  // finite のときのみ有効
    };

    struct bounds_result {
        bool feasible = false;
        std::optional<T> lower, upper;  // 実行可能で nullopt なら、その側に非有界
    };

    struct solution_result {
        status state = status::infeasible;
        T value{};
        std::vector<T> values;  // finite のときのみ要素数 n
    };

private:
    struct edge {
        int from, to;
        T weight;
        int next, prev;  // 同じ始点を持つ次の辺、同じ終点を持つ次の辺
    };

    // 浮動小数点ではキューの優先度や解の復元を広い精度で計算する。
    using key = std::conditional_t<std::numeric_limits<T>::is_integer, T, long double>;

    struct search {
        int source = -1;
        std::vector<T> dist;  // 元の重みでの距離。キューの優先度だけに簡約距離を使う。
        int stamp = 0;
        std::vector<int> mark;  // stamp は確定、-stamp は候補、それ以外は未到達
        using entry = std::pair<key, int>;
        std::priority_queue<entry, std::vector<entry>, std::greater<entry>> queue;
    };

    struct row {
        std::vector<T> dist;
        std::vector<unsigned char> known;
    };

    int n, vertices;
    dc_method method;
    std::vector<edge> edges;
    std::vector<int> out, in;
    std::vector<T> potential;
    int checked = 0;
    bool impossible = false;

    std::vector<int> depth;
    search forward, backward;
    std::vector<row> matrix;

    void add_edge(int u, int v, T w) {
        const int id = snapshot();
        edges.push_back({u, v, w, out[u], in[v]});
        out[u] = in[v] = id;
    }

    // 符号付き整数では演算の前に検査する。NDEBUG 定義時には通常の加減算だけが残る。
    template<class U>
    static U add(U a, U b) {
        if constexpr (std::numeric_limits<U>::is_integer) assert(!__builtin_add_overflow_p(a, b, U{}));
        else assert(std::isfinite(a + b));
        return a + b;
    }

    template<class U>
    static U sub(U a, U b) {
        if constexpr (std::numeric_limits<U>::is_integer) assert(!__builtin_sub_overflow_p(a, b, U{}));
        else assert(std::isfinite(a - b));
        return a - b;
    }

    bool relax(const edge& e) {
        const T candidate = add(potential[e.from], e.weight);
        if (candidate >= potential[e.to]) return false;
        potential[e.to] = candidate;
        return true;
    }

    bool spfa() {
        // 新辺を直接緩和する。変化した終点だけを起点とし、同じ始点の既存辺の再走査を避ける。
        if (depth.empty()) depth.assign(vertices, -1);
        std::deque<int> queue;
        for (int i = checked; i < snapshot(); ++i) {
            const edge& e = edges[i];
            if (!relax(e)) continue;
            if (e.from == e.to) return false;
            if (depth[e.to] < 0) {
                depth[e.to] = 0;
                queue.push_back(e.to);
            }
        }

        // 初回走査後の値を起点とする経路長を記録し、V 辺に達した時点で負閉路を検出する。
        while (!queue.empty()) {
            const int u = queue.front();
            queue.pop_front();
            const int length = depth[u] + 1;
            depth[u] = -1;
            for (int i = out[u]; i != -1; i = edges[i].next) {
                const edge& e = edges[i];
                if (!relax(e)) continue;
                if (length >= vertices) return false;
                if (depth[e.to] < 0) queue.push_back(e.to);
                depth[e.to] = length;
            }
        }
        return true;
    }

    bool bellman_ford(int count) {
        // 対象の頂点数と同じ回数の走査でも改善が続くなら負閉路がある。
        for (int pass = 0; pass < count; ++pass) {
            bool changed = false;
            for (const edge& e : edges) changed |= relax(e);
            if (!changed) return true;
        }
        return false;
    }

    bool scc_bellman_ford() {
        // 非再帰の Tarjan 法。探索途中の頂点と、まだ成分が決まっていない頂点を別々に管理する。
        std::vector<int> order(vertices, -1), low(vertices), cursor = out, path, active;
        std::vector<int> component(vertices, -1), sizes;
        int timer = 0;
        auto enter = [&](int u) {
            low[u] = order[u] = timer++;
            active.push_back(u);
            path.push_back(u);
        };
        for (int s = 0; s < vertices; ++s) {
            if (order[s] != -1 || (out[s] == -1 && in[s] == -1)) continue;
            enter(s);
            while (!path.empty()) {
                const int u = path.back();
                int& i = cursor[u];

                // 未探索の子へ降りる。探索中の頂点への辺なら到達できる最小の訪問番号を更新する。
                if (i != -1) {
                    const int v = edges[i].to;
                    i = edges[i].next;
                    if (order[v] == -1) enter(v);
                    else if (component[v] == -1) low[u] = std::min(low[u], order[v]);
                    continue;
                }

                // 帰りがけに親へ結果を渡す。成分の根に戻ったら逆トポロジカル順に番号を振る。
                path.pop_back();
                if (!path.empty()) low[path.back()] = std::min(low[path.back()], low[u]);
                if (order[u] != low[u]) continue;
                const int id = static_cast<int>(sizes.size());
                sizes.push_back(0);
                while (true) {
                    const int v = active.back();
                    active.pop_back();
                    component[v] = id;
                    ++sizes.back();
                    if (v == u) break;
                }
            }
        }

        // 孤立点を除いて1成分なら、辺はすべて内部辺なので直接走査する。
        if (sizes.size() == 1) return bellman_ford(sizes[0]);

        // 成分 c の内部辺を 2c、外部への辺を 2c+1 に分類し、入力順を保って並べる。
        auto bucket = [&](const edge& e) {
            const int c = component[e.from];
            return 2 * c + (c != component[e.to]);
        };
        std::vector<int> start(2 * sizes.size() + 1), ids(edges.size());
        for (const edge& e : edges) ++start[bucket(e)];
        std::partial_sum(start.begin(), start.end(), start.begin());
        for (int i = snapshot() - 1; i >= 0; --i) {
            ids[--start[bucket(edges[i])]] = i;
        }

        // 先行成分からの緩和は完了済み。内部辺だけを反復走査し、成分間の辺は1回緩和する。
        for (int c = static_cast<int>(sizes.size()) - 1; c >= 0; --c) {
            const int b = 2 * c;
            for (int pass = 0; pass < sizes[c]; ++pass) {
                bool changed = false;
                for (int j = start[b]; j < start[b + 1]; ++j) changed |= relax(edges[ids[j]]);
                if (!changed) break;
                if (pass + 1 == sizes[c]) return false;
            }
            for (int j = start[b + 1]; j < start[b + 2]; ++j) relax(edges[ids[j]]);
        }
        return true;
    }

    // u -> v を経由する経路で全行を更新する。中継点 k の追加は u = v = k, w = 0 に相当する。
    template<bool inserting>
    void extend(int u, int v, T w) {
        const row& src = matrix[v];
        const int end = n + src.known[n];
        const auto last = src.known.begin() + n;
        const bool full = std::find(src.known.begin(), last, 0) == last;

        // 負閉路がないとき v 行と u 列は不変。v までの距離が改善しなければその行は更新不要。
        for (int i = 0; i < vertices; ++i) {
            row& dst = matrix[i];
            if (i == v || !dst.known[u]) continue;
            const T left = inserting ? add(dst.dist[u], w) : dst.dist[u];
            if (inserting && dst.known[v] && dst.dist[v] <= left) continue;
            if (full) {
                std::fill_n(dst.known.begin(), end, 1);
                T* result = dst.dist.data();
                const T* right = src.dist.data();
                for (int j = 0; j < end; ++j) result[j] = std::min(result[j], add(left, right[j]));
            } else {
                for (int j = 0; j < end; ++j) {
                    if (!src.known[j]) continue;
                    dst.dist[j] = std::min(dst.dist[j], add(left, src.dist[j]));
                    dst.known[j] = 1;
                }
            }
        }
    }

    bool floyd_warshall() {
        // 距離の最大値も有限値として扱うため、到達可能性は別に保つ。
        const T inf = std::numeric_limits<T>::max();
        matrix.assign(vertices, row{std::vector<T>(vertices, inf), std::vector<unsigned char>(vertices)});
        for (int i = 0; i < vertices; ++i) {
            matrix[i].dist[i] = 0;
            matrix[i].known[i] = 1;
        }
        for (const edge& e : edges) {
            row& r = matrix[e.from];
            r.dist[e.to] = std::min(r.dist[e.to], e.weight);
            r.known[e.to] = 1;
        }

        // 負閉路上で距離を繰り返し小さくしないよう、中継点に使う前に対角成分を調べる。
        for (int k = 0; k < vertices; ++k) {
            if (matrix[k].dist[k] < 0) return false;
            extend<false>(k, k, 0);
        }

        // 各列の最小値は、全頂点に重み0で接続した超始点からの距離となる。
        for (const row& r : matrix) {
            for (int j = 0; j < vertices; ++j) {
                if (r.known[j]) potential[j] = std::min(potential[j], r.dist[j]);
            }
        }
        return true;
    }

    bool update_floyd(const edge& e) {
        const int u = e.from, v = e.to;
        const T w = e.weight;
        if (matrix[u].known[v] && matrix[u].dist[v] <= w) return true;
        const row& src = matrix[v];
        if (src.known[u] && add(src.dist[u], w) < 0) return false;

        extend<true>(u, v, w);

        // 超始点からの距離も同じ新辺で更新する。
        const T base = add(potential[u], w);
        if (base < potential[v]) {
            for (int j = 0; j < vertices; ++j) {
                if (src.known[j]) potential[j] = std::min(potential[j], add(base, src.dist[j]));
            }
        }
        return true;
    }

    bool solve() {
        // 今の解が追加辺をすべて満たすなら、疎グラフでは成分分解や再緩和を省ける。
        if (method != dc_method::floyd_warshall) {
            while (checked < snapshot()) {
                const edge& e = edges[checked];
                if (add(potential[e.from], e.weight) < potential[e.to]) break;
                ++checked;
            }
            if (checked == snapshot()) return true;
            if (method == dc_method::spfa) return spfa();
            if (method == dc_method::bellman_ford) return bellman_ford(vertices);
            return scc_bellman_ford();
        }

        // 一度に多数の辺を追加した場合は、全点対距離を作り直す。
        if (matrix.empty() || snapshot() - checked >= vertices) {
            return floyd_warshall();
        }
        for (int i = checked; i < snapshot(); ++i) {
            if (!update_floyd(edges[i])) return false;
        }
        return true;
    }

    key reduced(int s, int v, T distance, bool reverse) const {
        const int from = reverse ? v : s, to = reverse ? s : v;
        return sub(add(key(distance), key(potential[from])), key(potential[to]));
    }

    void settle(int s, int target, bool reverse) {
        search& cache = reverse ? backward : forward;
        auto& d = cache.dist;
        auto& mark = cache.mark;
        auto& queue = cache.queue;

        // 探索を切り替えるたびに全頂点を初期化せず、探索番号で有効な距離を区別する。
        if (cache.source != s) {
            if (cache.stamp == 0 || cache.stamp == INT_MAX) {
                d.resize(vertices);
                mark.assign(vertices, 0);
                cache.stamp = 0;
            }
            cache.source = s;
            ++cache.stamp;
            queue = {};
            d[s] = 0;
            mark[s] = -cache.stamp;
            queue.emplace(0, s);
        }
        const int stamp = cache.stamp;
        if (mark[target] == stamp) return;

        // 元の辺重みで距離を足し、ポテンシャルの加減算による桁落ちが答えに入らないようにする。
        while (!queue.empty()) {
            const int u = queue.top().second;
            queue.pop();
            if (mark[u] == stamp) continue;
            mark[u] = stamp;
            for (int i = reverse ? in[u] : out[u]; i != -1; ) {
                const edge& e = edges[i];
                i = reverse ? e.prev : e.next;
                const int v = reverse ? e.from : e.to;
                if constexpr (!std::numeric_limits<T>::is_integer) {
                    if (mark[v] == stamp) continue;
                }
                const T candidate = add(d[u], e.weight);
                if (std::abs(mark[v]) == stamp && d[v] <= candidate) continue;
                d[v] = candidate;
                mark[v] = -stamp;
                queue.emplace(reduced(s, v, candidate, reverse), v);
            }
            // 目的地の出辺を処理してから止め、次回の問い合わせでここから再開する。
            if (u == target) break;
        }
    }

    // 確定した距離だけを返す。逆向きでも距離そのものの符号は変えない。
    std::optional<T> distance(int s, int v, bool reverse) const {
        if (s == v) return 0;
        if (method == dc_method::floyd_warshall) {
            const int from = reverse ? v : s, to = reverse ? s : v;
            if (matrix.empty() || !matrix[from].known[to]) return std::nullopt;
            return matrix[from].dist[to];
        }
        const search& cache = reverse ? backward : forward;
        if (cache.mark[v] != cache.stamp) return std::nullopt;
        return cache.dist[v];
    }

    std::optional<T> query(int s, int v, bool reverse) {
        if (s != v && method != dc_method::floyd_warshall) settle(s, v, reverse);
        auto d = distance(s, v, reverse);
        if (reverse && d) *d = sub(T{}, *d);
        return d;
    }

    bound_result limit(int s, int v, bool reverse) {
        if (!feasible()) return {};
        const auto value = query(s, v, reverse);
        if (!value) return {status::unbounded, {}};
        return {status::finite, *value};
    }

    // 定数頂点を 0 に戻し、各変数の値を返す。
    template<class Value>
    std::vector<T> normalized(Value value) const {
        const key base = value(n);
        std::vector<T> values(n);
        for (int i = 0; i < n; ++i) {
            const key x = sub(value(i), base);
            assert(std::numeric_limits<T>::lowest() <= x && x <= std::numeric_limits<T>::max());
            values[i] = static_cast<T>(x);
        }
        return values;
    }

    template<bool reverse>
    solution_result optimum(int s, int v) {
        const auto best = limit(s, v, reverse);
        if (best.state != status::finite) return {best.state, {}, {}};

        // 目標までの簡約距離で打ち切る。未確定頂点の本当の距離はすべて cap 以上となる。
        const key cap = reduced(s, v, reverse ? sub(T{}, best.value) : best.value, reverse);
        auto value = [&](int i) {
            if (cap == 0) return key(potential[i]);
            const auto d = distance(s, i, reverse);
            const key offset = d ? std::min(cap, reduced(s, i, *d, reverse)) : cap;
            return reverse ? sub(key(potential[i]), offset) : add(key(potential[i]), offset);
        };
        return {best.state, best.value, normalized(value)};
    }

    bounds_result range(int s, int v) {
        if (!feasible()) return {};
        return {true, query(s, v, true), query(s, v, false)};
    }

    void check(int v) const {
        assert(0 <= v && v < n);
        (void)v;
    }

public:
    // 変数を count 個持つ空の制約系を作る O(V)
    explicit difference_constraints(int count, dc_method algorithm = dc_method::spfa)
        : n(count), vertices(n + 1), method(algorithm), out(vertices, -1), in(vertices, -1),
          potential(vertices, T{}) {
        assert(n >= 0);
    }

    // 変数の個数を返す O(1)
    int size() const { return n; }

    // 内部辺の格納領域を予約する（区間・等式・絶対値は各2辺） O(E)
    void reserve_edges(std::size_t count) { edges.reserve(count); }

    // 現在の辺数を巻き戻し位置として返す O(1)
    int snapshot() const { return static_cast<int>(edges.size()); }

    // 同じ制約列上の保存位置まで末尾 k 辺を取り消す O(k)、判定済みの辺を取り消す場合は O(k+V)
    void rollback(int mark) {
        assert(0 <= mark && mark <= snapshot());

        // 辺の追加と逆の順序で、正逆の隣接リストを復元する。
        while (snapshot() > mark) {
            const edge& e = edges.back();
            out[e.from] = e.next;
            in[e.to] = e.prev;
            edges.pop_back();
        }

        // 未判定の辺だけを捨てた場合は判定結果をそのまま使える。
        if (checked <= mark) return;
        checked = 0;
        impossible = false;
        std::fill(potential.begin(), potential.end(), T{});
        depth.clear();
        matrix.clear();
        forward.source = backward.source = -1;
    }

    // x[v] - x[u] <= upper を追加する 償却 O(1)
    void add_upper(int u, int v, T upper) {
        check(u);
        check(v);
        add_edge(u, v, upper);
    }

    // x[v] - x[u] >= lower を追加する 償却 O(1)
    void add_lower(int u, int v, T lower) {
        add_upper(v, u, sub(T{}, lower));
    }

    // lower <= x[v] - x[u] <= upper を追加する 償却 O(1)
    void add_bounds(int u, int v, T lower, T upper) {
        add_upper(u, v, upper);
        add_lower(u, v, lower);
    }

    // x[v] - x[u] == value を追加する 償却 O(1)
    void add_equal(int u, int v, T value) { add_bounds(u, v, value, value); }

    // |x[v] - x[u]| <= radius を追加する 償却 O(1)
    void add_abs_upper(int u, int v, T radius) {
        add_upper(u, v, radius);
        add_upper(v, u, radius);
    }

    // x[v] <= upper を追加する 償却 O(1)
    void add_upper(int v, T upper) {
        check(v);
        add_edge(n, v, upper);
    }

    // x[v] >= lower を追加する 償却 O(1)
    void add_lower(int v, T lower) {
        check(v);
        add_edge(v, n, sub(T{}, lower));
    }

    // lower <= x[v] <= upper を追加する 償却 O(1)
    void add_bounds(int v, T lower, T upper) {
        add_upper(v, upper);
        add_lower(v, lower);
    }

    // x[v] == value を追加する 償却 O(1)
    void add_equal(int v, T value) { add_bounds(v, value, value); }

    // 全制約を同時に満たせるか判定する O(F)
    bool feasible() {
        if (!impossible && checked != snapshot()) {
            // 実際に追加分を反映する時点でだけ、変更前の探索を無効にする。
            forward.source = backward.source = -1;
            impossible = !solve();
            checked = snapshot();
        }
        return !impossible;
    }

    // 任意の実行可能解を返す（矛盾なら nullopt） O(F+V)
    std::optional<std::vector<T>> assignment() {
        if (!feasible()) return std::nullopt;
        return normalized([&](int i) { return key(potential[i]); });
    }

    // x[v] - x[u] の最大値を返す O(F+Q)
    bound_result maximum(int u, int v) {
        check(u);
        check(v);
        return limit(u, v, false);
    }

    // x[v] - x[u] の最小値を返す O(F+Q)
    bound_result minimum(int u, int v) {
        check(u);
        check(v);
        return limit(u, v, true);
    }

    // x[v] - x[u] の下限と上限を返す O(F+Q)
    bounds_result bounds(int u, int v) {
        check(u);
        check(v);
        return range(u, v);
    }

    // x[v] の最大値を返す O(F+Q)
    bound_result maximum(int v) {
        check(v);
        return limit(n, v, false);
    }

    // x[v] の最小値を返す O(F+Q)
    bound_result minimum(int v) {
        check(v);
        return limit(n, v, true);
    }

    // x[v] の下限と上限を返す O(F+Q)
    bounds_result bounds(int v) {
        check(v);
        return range(n, v);
    }

    // x[v] - x[u] の最大値と達成解を返す O(F+Q+V)
    solution_result maximum_solution(int u, int v) {
        check(u);
        check(v);
        return optimum<false>(u, v);
    }

    // x[v] - x[u] の最小値と達成解を返す O(F+Q+V)
    solution_result minimum_solution(int u, int v) {
        check(u);
        check(v);
        return optimum<true>(u, v);
    }

    // x[v] の最大値と達成解を返す O(F+Q+V)
    solution_result maximum_solution(int v) {
        check(v);
        return optimum<false>(n, v);
    }

    // x[v] の最小値と達成解を返す O(F+Q+V)
    solution_result minimum_solution(int v) {
        check(v);
        return optimum<true>(n, v);
    }
};

#if __INCLUDE_LEVEL__ == 0
namespace difference_constraints_test {
using ll = long long;
using solver = difference_constraints<>;
using state = solver::status;
constexpr dc_method methods[] = {dc_method::spfa, dc_method::bellman_ford,
                                 dc_method::scc_bellman_ford, dc_method::floyd_warshall};
long long checks = 0;

void expect(bool condition, int line) {
    ++checks;
    if (!condition) {
        std::cerr << "検証失敗 行 " << line << " / 判定番号 " << checks << '\n';
        std::abort();
    }
}

#define DC_CHECK(expr) expect((expr), __LINE__)

struct arc {
    int u, v;
    ll w;
};

// 各始点から、使える辺数を1ずつ増やす素朴な動的計画法で距離を求める。
struct reference {
    static constexpr ll inf = 1LL << 50;
    bool feasible = true;
    std::vector<std::vector<ll>> dist;

    // 全始点の最短距離と負閉路の有無を求める O(V^2(V+E))
    reference(int vertices, const std::vector<arc>& edges)
        : dist(vertices, std::vector<ll>(vertices, inf)) {
        for (int s = 0; s < vertices; ++s) {
            dist[s][s] = 0;

            // 各反復で直前の配列だけを参照する。V 本目で改善すれば負閉路がある。
            for (int k = 0; k < vertices; ++k) {
                auto next = dist[s];
                for (auto [u, v, w] : edges) {
                    if (dist[s][u] != inf) next[v] = std::min(next[v], dist[s][u] + w);
                }
                if (next == dist[s]) break;
                if (k + 1 == vertices) feasible = false;
                dist[s].swap(next);
            }
        }
    }
};

void verify_values(const std::vector<ll>& x, int n, const std::vector<arc>& edges) {
    DC_CHECK(static_cast<int>(x.size()) == n);
    auto value = [&](int i) { return i == n ? 0LL : x[i]; };
    for (auto [u, v, w] : edges) DC_CHECK(value(v) - value(u) <= w);
}

void verify(solver& dc, const std::vector<arc>& edges, const reference& ref, int sample) {
    const int n = dc.size();
    DC_CHECK(dc.snapshot() == static_cast<int>(edges.size()));
    const auto x = dc.assignment();
    DC_CHECK(x.has_value() == ref.feasible);
    DC_CHECK(dc.feasible() == ref.feasible);
    if (x) verify_values(*x, n, edges);

    // 全変数と全順序対について、片側の限界と区間の両方を検証する。
    for (int u = 0; u <= n; ++u) {
        for (int v = 0; v < n; ++v) {
            const auto range = u == n ? dc.bounds(v) : dc.bounds(u, v);
            DC_CHECK(range.feasible == ref.feasible);
            for (bool lower : {true, false}) {
                const auto b = lower ? (u == n ? dc.minimum(v) : dc.minimum(u, v))
                                     : (u == n ? dc.maximum(v) : dc.maximum(u, v));
                const ll d = lower ? ref.dist[v][u] : ref.dist[u][v];
                const auto expected = !ref.feasible ? state::infeasible
                                    : d == reference::inf ? state::unbounded : state::finite;
                DC_CHECK(b.state == expected);
                const auto side = lower ? range.lower : range.upper;
                DC_CHECK(side.has_value() == (expected == state::finite));
                if (side) DC_CHECK(b.value == *side && b.value == (lower ? -d : d));

                // 抽出した目的について、すべての制約と最適値の達成を独立に確認する。
                if (sample >= 0 && sample != u * n + v) continue;
                const auto sol = lower ? (u == n ? dc.minimum_solution(v) : dc.minimum_solution(u, v))
                                       : (u == n ? dc.maximum_solution(v) : dc.maximum_solution(u, v));
                DC_CHECK(sol.state == expected);
                if (!side) {
                    DC_CHECK(sol.values.empty());
                    continue;
                }
                verify_values(sol.values, n, edges);
                DC_CHECK(sol.value == *side);
                DC_CHECK(sol.values[v] - (u == n ? 0 : sol.values[u]) == sol.value);
            }
        }
    }
}

void fixed(dc_method method) {
    // 変数なし、辺なし、自己ループ、独立した負閉路、矛盾からの復帰。
    solver empty(0, method);
    DC_CHECK(empty.feasible() && empty.assignment()->empty());
    solver dc(5, method);
    dc.reserve_edges(20);
    verify(dc, {}, reference(6, {}), -1);
    dc.add_upper(1, 1, 0);
    const int m = dc.snapshot();
    dc.add_upper(1, 1, -1);
    DC_CHECK(!dc.feasible());
    dc.add_equal(2, 7);
    DC_CHECK(!dc.assignment());
    dc.rollback(m);
    DC_CHECK(dc.feasible());
    dc.add_upper(3, 4, -1);
    dc.add_upper(4, 3, 0);
    DC_CHECK(dc.maximum(0, 1).state == state::infeasible);
    dc.rollback(0);

    // 交互に基準・方向を変え、平行辺の追加と巻き戻しでキャッシュを検証する。
    dc.add_equal(0, 1);
    dc.add_bounds(0, 1, 2, 5);
    dc.add_equal(1, 2, 3);
    dc.add_abs_upper(2, 3, 4);
    dc.add_upper(4, 1, 8);
    const std::vector<arc> edges{{5,0,1},{0,5,-1},{0,1,5},{1,0,-2},{1,2,3},
                                 {2,1,-3},{2,3,4},{3,2,4},{4,1,8}};
    verify(dc, edges, reference(6, edges), -1);
    const int saved = dc.snapshot();
    dc.add_upper(0, 1, 4);
    DC_CHECK(dc.maximum(2).value == 8 && dc.minimum(2).value == 6);
    dc.add_lower(0, 1, 5);
    DC_CHECK(!dc.feasible());
    dc.rollback(saved);
    DC_CHECK(dc.maximum(2).value == 9);
    dc.add_bounds(0, 4, 3);
    dc.rollback(saved);
    DC_CHECK(dc.minimum(2).value == 6);
    dc.add_abs_upper(3, 4, -1);
    DC_CHECK(!dc.feasible());

    // 目的地で打ち切った直後に解を復元し、その先の頂点への探索を再開する。
    solver path(5, method);
    path.add_upper(0, 1, 3);
    path.add_upper(0, 2, 100);
    path.add_upper(1, 2, 4);
    path.add_upper(2, 3, 2);
    const auto partial = path.maximum_solution(0, 1);
    DC_CHECK(partial.value == 3 && partial.values[1] - partial.values[0] == 3);
    verify_values(partial.values, 5, {{0,1,3},{0,2,100},{1,2,4},{2,3,2}});
    DC_CHECK(path.maximum(0, 3).value == 9);
    DC_CHECK(path.maximum(0, 2).value == 7);
    DC_CHECK(path.maximum(0, 4).state == state::unbounded);
    DC_CHECK(path.minimum_solution(3, 2).value == -2);
    DC_CHECK(path.minimum(3, 0).value == -9);

    // 区間の向き、巨大な有限値、符号反転、64 bit を超える経路和。
    solver bad(1, method);
    bad.add_bounds(0, 1, 0);
    DC_CHECK(!bad.feasible());
    solver large(2, method);
    large.add_upper(0, 1, LLONG_MAX);
    DC_CHECK(large.bounds(0, 1).upper == LLONG_MAX);
    DC_CHECK(large.maximum_solution(0, 1).value == LLONG_MAX);
    solver small(1, method);
    small.add_lower(0, INT_MIN);
    DC_CHECK(small.minimum(0).value == static_cast<ll>(INT_MIN));
    difference_constraints<__int128_t> wide(5, method);
    wide.add_lower(0, LLONG_MIN);
    for (int i = 0; i < 4; ++i) wide.add_upper(i, i + 1, LLONG_MAX);
    DC_CHECK(wide.minimum(0).value == static_cast<__int128_t>(LLONG_MIN));
    DC_CHECK(wide.maximum_solution(0, 4).value == static_cast<__int128_t>(LLONG_MAX) * 4);

    // 正確に表現できる2進小数の制約。
    difference_constraints<double> fractional(2, method);
    fractional.add_equal(0, -0.5);
    fractional.add_bounds(0, 1, 0.25, 1.25);
    DC_CHECK(fractional.minimum(1).value == -0.25);
    DC_CHECK(fractional.maximum_solution(1).values[1] == 0.75);
}

void regression(dc_method method) {
    // 正の閉路を1周した候補は long long の範囲を超えるため、広い型で計算する。
    difference_constraints<__int128_t> cycle(2, method);
    cycle.add_upper(0, 1, LLONG_MAX);
    cycle.add_upper(1, 0, 1);
    const auto interval = cycle.bounds(0, 1);
    DC_CHECK(interval.feasible && interval.lower == -1 && interval.upper == LLONG_MAX);
    difference_constraints<__int128_t> online(2, method);
    online.add_upper(0, 1, LLONG_MAX);
    DC_CHECK(online.feasible());
    online.add_upper(1, 0, 1);
    DC_CHECK(online.minimum(0, 1).value == -1 && online.maximum(0, 1).value == LLONG_MAX);

    // 負閉路を何周かすると int の下限を超える。取り消した後の状態も検証する。
    solver negative(5, method);
    negative.add_upper(0, 1, -1000000000);
    const int mark = negative.snapshot();
    negative.add_upper(1, 0, 0);
    DC_CHECK(!negative.feasible());
    negative.rollback(mark);
    DC_CHECK(negative.maximum(0, 1).value == -1000000000);

    // 簡約距離や解の平行移動に long long を超える幅が必要なケース。
    difference_constraints<__int128_t> huge(3, method);
    huge.add_upper(2, 1, -LLONG_MAX);
    huge.add_upper(0, 1, LLONG_MAX);
    huge.add_upper(0, 2, LLONG_MAX);
    DC_CHECK(huge.maximum(0, 1).value == 0);
    difference_constraints<__int128_t> reverse(3, method);
    reverse.add_upper(1, 0, LLONG_MAX);
    reverse.add_upper(2, -2);
    const auto sol = reverse.minimum_solution(0, 1);
    DC_CHECK(sol.state == decltype(reverse)::status::finite && sol.value == -LLONG_MAX);
    DC_CHECK(sol.values[1] - sol.values[0] == sol.value && sol.values[2] <= -2);

    // 有限な経路を丸め誤差で未到達と判定しない。重みの桁差で最短距離を失わない。
    difference_constraints<double> decimal(4, method);
    decimal.add_upper(3, 0, -0.3);
    decimal.add_upper(0, 1, 0.1);
    decimal.add_upper(1, 2, -0.4);
    const auto upper = decimal.bounds(0, 2).upper;
    DC_CHECK(upper && std::abs(*upper + 0.3) < 1e-12);
    difference_constraints<double> mixed(3, method);
    mixed.add_upper(1, -1e16);
    mixed.add_upper(0, 1, 3.0);
    DC_CHECK(mixed.bounds(0, 1).upper == 3.0 && mixed.bounds(1, 0).lower == -3.0);

    // 始点を何度も切り替え、未判定の辺を取り消した後にも探索を再開する。
    solver split(6, method);
    split.add_upper(0, 1, 2);
    split.add_upper(1, 2, 4);
    split.add_upper(3, 4, -7);
    const int saved = split.snapshot();
    for (int i = 0; i < 20; ++i) {
        DC_CHECK(split.maximum(0, 1).value == 2);
        split.add_upper(0, 2, -3);
        split.rollback(saved);
        DC_CHECK(split.maximum(0, 2).value == 6);
        DC_CHECK(split.maximum(3, 2).state == state::unbounded);
        DC_CHECK(split.minimum(4, 3).value == 7);
        DC_CHECK(split.minimum(2, 3).state == state::unbounded);
    }
}

void randomized() {
    std::mt19937 rng(20261213);
    auto draw = [&](int width) { return static_cast<int>(rng() % static_cast<unsigned>(width)); };

    // 同じ操作を全方式と参照実装に与える。半数は既知の解を持つように生成する。
    for (int trial = 0; trial < 1200; ++trial) {
        const int n = 1 + draw(7);
        std::vector<solver> systems;
        for (auto m : methods) systems.emplace_back(n, m);
        std::vector<arc> edges;
        std::vector<int> marks{0};
        std::vector<int> value(n + 1);
        for (int i = 0; i < n; ++i) value[i] = draw(21) - 10;

        for (int step = 0; step < 48; ++step) {
            // 保存位置から別の枝へ進み、判定前・判定後・矛盾後の巻き戻しを混ぜる。
            if (draw(5) == 0) {
                const int pos = draw(static_cast<int>(marks.size()));
                for (auto& dc : systems) dc.rollback(marks[pos]);
                edges.resize(marks[pos]);
                marks.resize(pos + 1);
            } else {
                const int op = draw(9), u = op < 5 ? draw(n) : n, v = draw(n);
                const int mid = trial % 2 == 0 ? value[v] - value[u] : draw(17) - 8;
                const int lo = mid - draw(5), hi = mid + draw(5), radius = std::abs(mid) + draw(4);
                for (auto& dc : systems) {
                    switch (op) {
                        case 0: dc.add_upper(u, v, hi); break;
                        case 1: dc.add_lower(u, v, lo); break;
                        case 2: dc.add_bounds(u, v, lo, hi); break;
                        case 3: dc.add_equal(u, v, mid); break;
                        case 4: dc.add_abs_upper(u, v, radius); break;
                        case 5: dc.add_upper(v, hi); break;
                        case 6: dc.add_lower(v, lo); break;
                        case 7: dc.add_bounds(v, lo, hi); break;
                        case 8: dc.add_equal(v, mid); break;
                    }
                }

                // 参照側では制約を手で有向辺へ変換する。
                if (op == 3 || op == 8) {
                    edges.push_back({u, v, mid});
                    edges.push_back({v, u, -mid});
                } else if (op == 4) {
                    edges.push_back({u, v, radius});
                    edges.push_back({v, u, radius});
                } else {
                    if (op != 1 && op != 6) edges.push_back({u, v, hi});
                    if (op != 0 && op != 5) edges.push_back({v, u, -lo});
                }
                marks.push_back(static_cast<int>(edges.size()));
            }

            // 追加をまとめる場合と、毎回問い合わせる場合の両方を検証する。
            if (step != 47 && draw(3) == 0) continue;
            const reference ref(n + 1, edges);
            if (trial % 2 == 0) DC_CHECK(ref.feasible);
            const int sample = step == 47 ? -1 : draw(n * (n + 1));
            for (auto& dc : systems) verify(dc, edges, ref, sample);
        }
    }
}

void stress() {
    // 長い鎖と末尾の小さな強連結成分。再帰スタックを必要としないことも確認する。
    constexpr int n = 200000;
    solver chain(n, dc_method::scc_bellman_ford);
    chain.reserve_edges(n);
    for (int i = n - 2; i >= 0; --i) chain.add_upper(i, i + 1, -1);
    DC_CHECK(chain.maximum(0, n - 1).value == 1 - n);
    chain.add_upper(n - 1, n - 2, 0);
    DC_CHECK(!chain.feasible());

    // 1辺ごとの追加と判定により、再開時の経路長と更新の伝播を確認する。
    solver incremental(n);
    incremental.reserve_edges(n);
    for (int i = 1; i < n; ++i) {
        incremental.add_upper(i - 1, i, -1);
        DC_CHECK(incremental.feasible());
    }
    DC_CHECK(incremental.maximum(0, n - 1).value == 1 - n);

    // 密な負閉路で対角成分が負になった時点で終了できることを確認する。
    solver dense(60, dc_method::floyd_warshall);
    for (int i = 0; i < 60; ++i) {
        for (int j = 0; j < 60; ++j) {
            if (i != j) dense.add_upper(i, j, -1);
        }
    }
    DC_CHECK(!dense.feasible());
}
#undef DC_CHECK
}  // namespace difference_constraints_test

int main() {
    using namespace difference_constraints_test;
    for (auto method : methods) {
        fixed(method);
        regression(method);
    }
    randomized();
    stress();
    std::cout << "全テスト成功 (" << checks << " 件)\n";
}
#endif
