#pragma once
#include <bits/stdc++.h>

// 完全被覆：必須列をちょうど1回、任意列を高々1回使う行集合を探索する
// 列 ID は必須、任意の順に0始まり。各行は1個以上の必須列を含み、行内の列 ID は重複不可。
// 同じ所属の候補を別々に登録した場合も行 ID は異なる。得点は符号付きで、負の値も使える。
// 行・列・所属要素を合わせた添字は int に、全行の絶対得点の和は int64_t に収める。
// 再帰深さは必須列数以下。単一スレッドで使い、訪問者からの再入・変更・例外送出は対象外。
// 時間はソフトリミット。処理中の行の更新、探索状態の復元、訪問者の実行には余裕を取る。
class ExactCover {
    using Clock = std::chrono::steady_clock;
    using Score = std::int64_t;
    using Ids = std::span<const int>;

public:
    enum class Stop { first_solution, exhausted, time_limit, visitor_stop, limit_reached };
    // exhausted は探索完了。maximize なら最適または不能、期限時の best は発見済みの合法解。
    // time_limit_us は -1 で無制限、0 で即時終了。絶対期限との早い方を採用する。
    // どのリストも重複のない有効な行 ID を渡し、参照先を呼出し終了まで保持する。
    struct Options {
        Score time_limit_us = -1;
        Clock::time_point deadline = Clock::time_point::max();
        Ids required_rows{}, forbidden_rows{}, hint_rows{};
    };
    // rows は独立に所有する。列挙の訪問者に渡す span はその呼出し中だけ有効。
    struct Solution { std::vector<int> rows; Score score; };
    struct Result { Stop stop = Stop::exhausted; std::optional<Solution> best; };
    struct CountResult { int count; Stop stop; };

    // 停止理由を列挙子名で出力する O(1)
    friend std::ostream& operator<<(std::ostream& os, Stop stop) {
        switch (stop) {
            case Stop::first_solution: return os << "first_solution";
            case Stop::exhausted:      return os << "exhausted";
            case Stop::time_limit:     return os << "time_limit";
            case Stop::visitor_stop:   return os << "visitor_stop";
            case Stop::limit_reached:  return os << "limit_reached";
        }
        return os << "unknown";
    }
    // 得点と先頭20件までの行 ID を出力し、省略時は総数を添える O(min(行数, 20))
    friend std::ostream& operator<<(std::ostream& os, const Solution& s) {
        os << "score=" << s.score << ", rows=[";
        for (std::size_t i = 0; i < s.rows.size(); ++i) {
            if (i == 20) return os << ", ...] (" << s.rows.size() << " total)";
            if (i) os << ", ";
            os << s.rows[i];
        }
        return os << ']';
    }
    // 停止理由と発見済みの最良解を出力し、解がなければ none と表示する O(min(行数, 20))
    friend std::ostream& operator<<(std::ostream& os, const Result& result) {
        os << "stop=" << result.stop << ", best=";
        if (!result.best) return os << "none";
        return os << '{' << *result.best << '}';
    }
    // 停止理由と数えた解の件数を出力する O(1)
    friend std::ostream& operator<<(std::ostream& os, const CountResult& result) {
        return os << "stop=" << result.stop << ", count=" << result.count;
    }

private:
    // C++20 の URBG に result_type を補い、標準の整数分布には元の生成器を参照で渡す。
    template<class G> struct RandomRef {
        G& engine;
        using result_type = std::invoke_result_t<G&>;
        static constexpr result_type min() { return G::min(); }
        static constexpr result_type max() { return G::max(); }
        result_type operator()() { return engine(); }
    };
    enum class Mode { first, best, all, count };
    struct Node { int up, down, col, row, right = 0; };
    struct Column { int prev, next, size = 0; bool used = false; };
    struct Row {
        int begin, end, primary;
        bool hinted = false;
        Score score = 0, loss = 0;
    };
    struct Timer {
        Clock::time_point end;
        int remaining = 1024;
        explicit Timer(const Options& o) : end(o.deadline) {
            assert(o.time_limit_us >= -1);
            if (o.time_limit_us >= 0) {
                const auto now = Clock::now();
                const auto room = std::chrono::duration_cast<std::chrono::microseconds>(
                    Clock::time_point::max() - now).count();
                if (o.time_limit_us < room)
                    end = std::min(end, now + std::chrono::microseconds(o.time_limit_us));
            }
        }
        bool expired() const { return end != Clock::time_point::max() && Clock::now() >= end; }
        bool tick(int work) {
            remaining -= work;
            if (remaining > 0) return false;
            remaining = 1024;
            return expired();
        }
    };

    int primary_, min_primary_ = std::numeric_limits<int>::max();
    std::vector<Node> nodes_, saved_nodes_;
    std::vector<Column> cols_, saved_cols_;
    std::vector<Row> rows_;
    std::vector<int> path_;
    bool seen_many_fixed_ = false, dirty_ = true;
    int singleton_count_ = 0;
    Score root_bound_ = 0;
    Clock::duration bound_time_{};
    std::vector<double> priority_;  // 行追加や得点変更後、次に使うまでに無効化

    static Options defaults() { return {}; }

    int append(Ids first, Ids second, int offset, Score score) {
        const int id = static_cast<int>(rows_.size()), begin = static_cast<int>(nodes_.size());
        // 行の領域を一度で確保し、各所属を列の末尾と行内の次要素につなぐ。
        nodes_.resize(nodes_.size() + first.size() + second.size());
        int index = begin, required = 0;
        auto insert = [&](int col) {
            assert(col > 0 && col < static_cast<int>(cols_.size()));
            const int up = nodes_[col].up;
            assert(up == col || nodes_[up].row != id);
            nodes_[index] = {up, col, col, id, index + 1};
            nodes_[up].down = nodes_[col].up = index;
            ++cols_[col].size;
            required += col <= primary_;
            ++index;
        };
        for (int c : first) {
            assert(offset == 0 || (0 <= c && c < primary_));
            insert(c + 1);
        }
        for (int c : second) {
            assert(c >= 0);
            insert(c + offset + 1);
        }
        assert(required > 0);
        nodes_.back().right = begin;
        min_primary_ = std::min(min_primary_, required);
        singleton_count_ += index - begin == 1;
        rows_.push_back({.begin = begin, .end = index, .primary = required, .score = score});
        dirty_ = true;
        return id;
    }

    // 禁止行は全所属が外れる。固定行と競合すれば、先頭の列が使用済みか、先頭の所属が外れている。
    bool available(const Row& row) const {
        const int n = row.begin;
        const auto& first = nodes_[n];
        return !cols_[first.col].used && nodes_[first.up].down == n;
    }

    template<bool restore>
    void link_node(int n) {
        const auto& x = nodes_[n];
        nodes_[x.up].down = restore ? n : x.down;
        nodes_[x.down].up = restore ? n : x.up;
        cols_[x.col].size += restore ? 1 : -1;
    }

    // pivot に属する行から、pivot 以外の所属要素をすべて外す／戻す。
    template<bool restore>
    void toggle_others(int pivot) {
        for (int n = nodes_[pivot].right; n != pivot; n = nodes_[n].right) link_node<restore>(n);
    }

    void restore_rows(int c, int last) {
        for (int n = last; n != c; n = nodes_[n].up) toggle_others<true>(n);
    }
    void uncover(int c) {
        restore_rows(c, nodes_[c].up);
        cols_[cols_[c].prev].next = cols_[cols_[c].next].prev = c;
        cols_[c].used = false;
    }
    bool cover(int c, Timer& timer) {
        // 候補の多い列は処理中も期限を確認し、中断したら外した行だけを復元する。
        const bool heavy = cols_[c].size >= 32;
        for (int n = nodes_[c].down; n != c; n = nodes_[n].down) {
            if (heavy && timer.tick(16)) {
                restore_rows(c, nodes_[n].up);
                return false;
            }
            toggle_others<false>(n);
        }
        // 任意列は自身だけの環状リストなので、必須列と同じ削除式を使える。
        auto& col = cols_[c];
        cols_[col.prev].next = col.next;
        cols_[col.next].prev = col.prev;
        col.used = true;
        return true;
    }
    void release(int row, int end, int except) {
        for (int n = end; n-- > rows_[row].begin;)
            if (nodes_[n].col != except) uncover(nodes_[n].col);
    }
    bool select(int row, int except, Timer& timer) {
        const auto& r = rows_[row];
        for (int n = r.begin; n < r.end; ++n) {
            const int c = nodes_[n].col;
            if (c != except && !cover(c, timer)) {
                release(row, n, except);
                return false;
            }
        }
        return true;
    }

    // 先頭 keep 行を残し、追加で固定した行を選択時の逆順で戻す。
    void rollback(std::size_t keep) {
        while (path_.size() > keep) {
            const int r = path_.back();
            path_.pop_back();
            release(r, rows_[r].end, 0);
        }
    }

    bool prepare_bound(Timer& timer) {
        if (!dirty_) return true;
        const auto started = Clock::now();
        // 完成解では各必須列をちょうど1回使う。行得点を上から覆う列価格を作る。
        std::vector<Score> price(primary_ + 1, std::numeric_limits<Score>::lowest());
        // 単独行の本数が足りなければ、全列を単独行だけで覆えるか調べる走査を省く。
        int priced_columns = 0;
        if (singleton_count_ >= primary_) {
            for (const auto& r : rows_) {
                if (timer.tick(1)) return false;
                if (r.end != r.begin + 1) continue;
                auto& value = price[nodes_[r.begin].col];
                if (value == std::numeric_limits<Score>::lowest()) ++priced_columns;
                value = std::max(value, r.score);
            }
        }
        // 単独行を基にした仮の価格では、いずれかの行を上から押さえられなければ再分配する。
        auto update_losses = [&](bool tentative) {
            for (auto& r : rows_) {
                if (timer.tick(r.end - r.begin)) return false;
                Score sum = 0;
                for (int n = r.begin; n < r.end; ++n)
                    if (nodes_[n].col <= primary_) sum += price[nodes_[n].col];
                r.loss = sum - r.score;
                if (tentative && r.loss < 0) return false;
                assert(r.loss >= 0);
            }
            return true;
        };
        if (priced_columns != primary_ || !update_losses(true)) {
            // 仮の価格の検査で時間切れなら、再分配を始めずに終了する。
            if (timer.expired()) return false;
            // 各行の得点を必須列へ配り切り、列ごとに最大の取り分を使う。
            for (const auto& r : rows_) {
                if (timer.tick(r.end - r.begin)) return false;
                const Score base = r.score / r.primary;
                int extra = static_cast<int>(r.score % r.primary);
                for (int n = r.begin; n < r.end; ++n) {
                    const int c = nodes_[n].col;
                    if (c > primary_) continue;
                    const int unit = (extra > 0) - (extra < 0);
                    price[c] = std::max(price[c], base + unit);
                    extra -= unit;
                }
            }

            // 損失は列価格の和と行得点の差。列を共有する全行に余裕があれば、
            // その最小値だけ価格を下げても上界が成り立つ。正の価格を0までの範囲で下げる。
            if (!update_losses(false)) return false;
            for (int c = 1; c <= primary_; ++c) {
                Score delta = price[c];
                if (delta <= 0) continue;
                for (int n = nodes_[c].down; n != c && delta; n = nodes_[n].down) {
                    if (timer.tick(1)) return false;
                    delta = std::min(delta, rows_[nodes_[n].row].loss);
                }
                if (!delta) continue;
                price[c] -= delta;
                for (int n = nodes_[c].down; n != c; n = nodes_[n].down) {
                    if (timer.tick(1)) return false;
                    rows_[nodes_[n].row].loss -= delta;
                }
            }
        }
        root_bound_ = 0;
        for (int c = 1; c <= primary_; ++c)
            if (price[c] != std::numeric_limits<Score>::lowest()) root_bound_ += price[c];
        bound_time_ = Clock::now() - started;
        priority_.clear();
        dirty_ = false;
        return true;
    }

    // 小さい連結成分を個別に解く。全体の探索に戻るときだけ false を返す
    template<class RNG>
    bool solve_blocks(Score fixed_score, Timer& timer, Result& result, RNG& rng) {
        constexpr int max_columns = 20;
        std::vector<int> local(cols_.size(), -1), ids;
        struct Block { int primary, size, end; };
        std::vector<Block> blocks;
        for (int root = cols_[0].next; root; root = cols_[root].next) {
            if (local[root] >= 0) continue;
            if (!cols_[root].size) return true;  // 未被覆の必須列に候補がなく、全体が解なし
            // 任意列を共有する行も同じ成分。大きな成分が見つかったら、元の探索を使う。
            std::array<int, max_columns> columns{root};
            int size = 1, primary = 0;
            local[root] = 0;
            for (int i = 0; i < size; ++i) {
                const int c = columns[i];
                primary += c <= primary_;
                for (int n = nodes_[c].down; n != c; n = nodes_[n].down) {
                    const int id = nodes_[n].row;
                    if (timer.tick(1)) { result.stop = Stop::time_limit; return true; }
                    if (n == rows_[id].begin) ids.push_back(id);
                    // 行内は環状なので、各所属から次の列だけをたどっても全列に届く。
                    const int other = nodes_[nodes_[n].right].col;
                    if (local[other] >= 0) continue;
                    if (size == max_columns) return false;
                    local[other] = 0;
                    columns[size++] = other;
                }
            }
            int p = 0, s = primary;
            for (int c : std::span(columns).first(size)) local[c] = c <= primary_ ? p++ : s++;
            blocks.push_back({primary, size, static_cast<int>(ids.size())});
        }
        // 全成分の大きさが確定してから小表を構築する。部分問題は再分解を試す列数に達しない。
        Solution answer{path_, fixed_score};
        std::vector<int> local_hint;
        std::size_t finished = 0;
        bool proved = true;
        int begin = 0;
        for (auto [primary, size, end] : blocks) {
            ExactCover part(primary, size-primary);
            const auto group = Ids(ids).subspan(begin, end-begin);
            begin = end;
            local_hint.clear();
            std::array<int, max_columns> cells;
            for (int id : group) {
                int len = 0;
                for (int n = rows_[id].begin; n < rows_[id].end; ++n) cells[len++] = local[nodes_[n].col];
                if (timer.tick(len)) { result.stop = Stop::time_limit; break; }
                const int r = part.add_row(std::span(cells).first(len), rows_[id].score);
                if (rows_[id].hinted) local_hint.push_back(r);
            }
            if (result.stop == Stop::time_limit) break;
            // 残り時間を未処理の成分で分け、最初の難しい成分だけで使い切るのを避ける。
            auto end_time = timer.end;
            if (end_time != Clock::time_point::max() && finished + 1 < blocks.size()) {
                const auto now = Clock::now();
                end_time = now + (end_time - now) / static_cast<int>(blocks.size() - finished);
            }
            const auto best = part.run<Mode::best>({.deadline = end_time, .hint_rows = local_hint}, rng, nullptr);
            if (!best.best && !result.best) {
                // 局所期限で初解が得られなければ、残り時間で元の表から全体の合法解を探す。
                if (best.stop == Stop::time_limit && !timer.expired()) return false;
                result.stop = best.stop;
                return true;
            }
            // 合法な全体ヒントがある場合、時間内に開始できなかった成分もその前解で埋める。
            assert(best.best || best.stop == Stop::time_limit);
            const auto& chosen = best.best ? best.best->rows : local_hint;
            for (int id : chosen) {
                answer.rows.push_back(group[id]);
                answer.score += rows_[group[id]].score;
            }
            // 全体ヒントで時間切れを補える場合だけ、完了成分のヒントに印を付ける。
            if (result.best)
                for (int id : local_hint) local[nodes_[rows_[group[id]].begin].col] = -1;
            ++finished;
            proved &= best.stop == Stop::exhausted;
            if (best.stop == Stop::time_limit && timer.expired()) { result.stop = Stop::time_limit; break; }
        }
        // 解のそろった成分は採用し、未完の成分には検証済みの前解の行だけを戻す。
        if (finished < blocks.size()) {
            if (!finished || !result.best) return true;
            for (int r : result.best->rows) {
                if (local[nodes_[rows_[r].begin].col] < 0) continue;
                answer.rows.push_back(r);
                answer.score += rows_[r].score;
            }
        }
        if (!proved) result.stop = Stop::time_limit;
        result.best = std::move(answer);
        return true;
    }

    // 必須列の代替候補と任意列を空ける選択を比べ、最大化の分岐順を推定する
    bool rank_rows(const Timer& timer, std::vector<double>& ranking, bool local = false) {
        const auto now = Clock::now();
        const auto slice = (timer.end - now) / 4;
        // 上界の構築と同様に全候補を走査する。実測した構築時間を確保できる場合にだけ始める。
        if (slice <= bound_time_) return false;
        Timer budget({.deadline = now + slice});

        // 行の評価値は「行の得点＋各列からの寄与」。初回はすべての寄与を0とする。
        std::vector<double> message(nodes_.size()), field;
        field.reserve(rows_.size());
        std::vector<int> active;
        active.reserve(rows_.size());
        for (int r = 0; r < static_cast<int>(rows_.size()); ++r) {
            const auto& row = rows_[r];
            field.push_back(static_cast<double>(row.score));
            if (!local || available(row)) active.push_back(r);
            if (budget.tick(1)) return false;
        }
        std::vector<std::array<double, 2>> top(cols_.size());
        constexpr double absent = -std::numeric_limits<double>::infinity();
        const int passes = local ? 8 : 16;
        for (int pass = 0; pass < passes; ++pass) {
            // ある列へ届く値からは、その列が前回返した寄与を引く。列別に上位2件を集める。
            std::fill(top.begin(), top.end(), std::array{absent, absent});
            for (int r : active) {
                const auto& row = rows_[r];
                if (budget.tick(row.end - row.begin)) return !ranking.empty();
                for (int n = row.begin; n < row.end; ++n) {
                    auto& [first, second] = top[nodes_[n].col];
                    const double bid = field[r] - message[n];
                    if (bid >= first) { second = first; first = bid; }
                    else if (bid > second) second = bid;
                }
            }
            // 自分を除いた最良候補の値が、その列を占有する機会費用。古い寄与と半分ずつ混ぜる。
            for (int r : active) {
                const auto& row = rows_[r];
                if (budget.tick(row.end - row.begin)) return !ranking.empty();
                double value = static_cast<double>(row.score);
                for (int n = row.begin; n < row.end; ++n) {
                    const int c = nodes_[n].col;
                    const auto [first, second] = top[c];
                    double other = field[r] - message[n] == first ? second : first;
                    if (other == absent || (c > primary_ && other < 0)) other = 0;
                    message[n] = 0.5 * (message[n] - other);
                    value += message[n];
                }
                field[r] = value;
            }
            // 期限に達しても全行の更新を完了した回だけを使う。枝刈りは整数上界で行う。
            ranking = field;
        }
        return true;
    }

    // 完全なヒントを現条件・現得点で検証する。部分ヒントは探索順にだけ使う
    void read_hint(const Options& o, Timer& timer, Result& result, std::size_t& marked) {
        if (o.hint_rows.empty()) return;
        std::vector<unsigned char> seen(cols_.size());
        int covered = 0;
        Score value = 0;
        bool legal = true;
        for (int r : o.hint_rows) {
            assert(r >= 0 && r < static_cast<int>(rows_.size()) && !rows_[r].hinted);
            if (timer.tick(rows_[r].end - rows_[r].begin)) { result.stop = Stop::time_limit; return; }
            rows_[r].hinted = true;
            ++marked;
            value += rows_[r].score;
            covered += rows_[r].primary;
            for (int n = rows_[r].begin; n < rows_[r].end; ++n) {
                auto& used = seen[nodes_[n].col];
                legal &= !used;
                used = 1;
            }
        }
        if (!legal || covered != primary_) return;
        // リンクを変更する前に制約を確認し、その後の準備中に時間切れになっても解を返せるようにする。
        auto matches = [&](Ids ids, bool selected) {
            for (int r : ids) {
                assert(r >= 0 && r < static_cast<int>(rows_.size()));
                if (timer.tick(1)) { result.stop = Stop::time_limit; return false; }
                if (rows_[r].hinted != selected) return false;
            }
            return true;
        };
        if (matches(o.required_rows, true) && matches(o.forbidden_rows, false))
            result.best = Solution{{o.hint_rows.begin(), o.hint_rows.end()}, value};
    }

    // output は列挙では訪問者、計数では上限までの残り件数。
    template<Mode mode, class RNG, class Output>
    Result run(const Options& o, RNG&& rng, Output&& output) {
        Timer timer(o);
        Result result;
        if (timer.expired()) return {Stop::time_limit, {}};
        assert(path_.empty());
        std::size_t forbidden_count = 0, hint_count = 0;
        bool copied = false;
        auto run_query = [&] {
            if constexpr (mode == Mode::first || mode == Mode::best) {
                read_hint(o, timer, result, hint_count);
                if (result.stop == Stop::time_limit) return;
                if constexpr (mode == Mode::first) {
                    if (result.best) { result.stop = Stop::first_solution; return; }
                } else {
                    // 列ごとに全候補の損失を調整するので、固定・禁止で行を外す前に計算する。
                    if (!prepare_bound(timer)) { result.stop = Stop::time_limit; return; }
                    if (result.best && result.best->score == root_bound_) return;
                }
            }
            // 固定行が多い問い合わせが繰り返されたら、個々のリンクの巻き戻しを表の交換で置き換える。
            // 初回は通常の復元を使い、単発の問い合わせでは退避用のメモリを確保しない。
            if constexpr (mode == Mode::first || mode == Mode::count) {
                if (o.required_rows.size() * 12 >= cols_.size() && o.forbidden_rows.empty()) {
                    if (seen_many_fixed_) {
                        saved_nodes_ = nodes_;
                        saved_cols_ = cols_;
                        copied = true;
                    }
                    seen_many_fixed_ = true;
                }
            }
            // 一時禁止は他の行を消さず、指定された行自身の所属だけを外す。
            for (int r : o.forbidden_rows) {
                assert(r >= 0 && r < static_cast<int>(rows_.size()) && available(rows_[r]));
                if (timer.tick(rows_[r].end - rows_[r].begin)) { result.stop = Stop::time_limit; return; }
                ++forbidden_count;
                for (int n = rows_[r].begin; n < rows_[r].end; ++n) link_node<false>(n);
            }
            // 固定行どうし、または固定と禁止の衝突は解なしとして返す。
            Score score = 0, bound = root_bound_;
            int free_primary = primary_;
            for (int r : o.required_rows) {
                assert(r >= 0 && r < static_cast<int>(rows_.size()));
                if (timer.tick(rows_[r].end - rows_[r].begin)) { result.stop = Stop::time_limit; return; }
                if (!available(rows_[r])) return;
                if (!select(r, 0, timer)) { result.stop = Stop::time_limit; return; }
                path_.push_back(r);
                if constexpr (mode == Mode::best) bound -= rows_[r].loss;
                if constexpr (mode != Mode::count) score += rows_[r].score;
                free_primary -= rows_[r].primary;
            }
            if constexpr (mode == Mode::best) {
                // 固定で上界が下がり、検証済みの前解に届いたら探索は不要。
                // 全列を固定した場合は通常の探索と同じ終端で解を返す。
                if (result.best && bound <= result.best->score) return;
                if (free_primary >= 30 && solve_blocks(score, timer, result, rng)) return;
            }
            // 計数中に同じ残問題が現れたら、探索を完了した部分木の解数を再利用する。
            // 固定・禁止は問い合わせ内で一定。任意列を含む全列をビットで区別する。
            using Mask = std::bitset<128>;
            struct Entry { Mask remaining; int count; };
            constexpr int memo_size = 256;
            std::vector<Entry> memo;
            if constexpr (mode == Mode::count) {
                // 上限が小さい場合や任意列の方が多く同じ状態に合流しにくい場合は直接数える。
                const auto columns = cols_.size() - 1;
                if (output >= 64 && free_primary > min_primary_ && columns <= Mask{}.size()
                        && columns <= 2 * std::size_t(primary_))
                    memo.resize(memo_size);
            }

            int nodes_left = -1;
            // value は最大化では完成解の得点上界、計数では未被覆の必須列数、それ以外では選択済み得点。
            // 上界から行の損失を引くと、全必須列を覆った時点で選択行の得点合計に一致する。
            auto dfs = [&](auto&& self, Score value, Mask remaining = ~Mask{}) -> bool {
                if (timer.tick(32)) { result.stop = Stop::time_limit; return false; }
                if constexpr (mode == Mode::best) {
                    if (nodes_left == 0 && result.best) return false;
                    if (nodes_left > 0) --nodes_left;
                }
                // 必須列が尽きたら合法解。列挙では訪問者がその場で止められる。
                int col = cols_[0].next;
                Entry* entry = nullptr;
                int before = 0;
                if constexpr (mode == Mode::count) {
                    // 生きている行は未被覆列だけを使う。残りが最小行幅以下なら、先頭列の候補は
                    // どれもそれだけで完成する。すでに全列が埋まっている場合は空の追加選択が1通り。
                    if (value <= min_primary_) {
                        output -= std::min(output, col ? cols_[col].size : 1);
                        return output != 0;
                    }
                    // 未被覆の必須列があるので全ビット0の空き枠とは一致しない。
                    if (!memo.empty()) {
                        entry = &memo[std::hash<Mask>{}(remaining) % memo_size];
                        if (entry->remaining == remaining) {
                            output -= std::min(output, entry->count);
                            return output != 0;
                        }
                        before = output;
                    }
                } else if (!col) {
                    if constexpr (mode == Mode::all) {
                        if (!output(Ids(path_), value)) result.stop = Stop::visitor_stop;
                        else if (timer.expired()) result.stop = Stop::time_limit;
                    } else {
                        result.best = Solution{path_, value};
                        if constexpr (mode == Mode::first) result.stop = Stop::first_solution;
                    }
                    return result.stop == Stop::exhausted;
                }
                // MRV で必須列を選ぶ。大きな表の初解・列挙・計数では、強制行を見つけた時点で進む。
                const int threshold = (mode != Mode::best && primary_ >= 128) ? 1 : 0;
                if (cols_[col].size > threshold) {
                    for (int c = cols_[col].next; c; c = cols_[c].next) {
                        if (primary_ >= 4096 && timer.tick(1)) { result.stop = Stop::time_limit; return false; }
                        if (cols_[c].size >= cols_[col].size) continue;
                        col = c;
                        if (cols_[c].size <= threshold) break;
                    }
                }
                const int size = cols_[col].size;
                if (size == 0) return true;
                int start = nodes_[col].down;
                if constexpr (!std::is_same_v<std::remove_cvref_t<RNG>, std::nullptr_t>) {
                    if (size > 1) {
                        int skip = std::uniform_int_distribution<int>(0, size - 1)(rng);
                        while (skip-- > 0) {
                            if (size >= 4096 && timer.tick(1)) { result.stop = Stop::time_limit; return false; }
                            start = nodes_[start].down;
                        }
                    }
                }
                // 合法解を得るまでは部分ヒントを優先し、最大化では次に上界の損失で選ぶ。
                // 前の問い合わせで推定した順位も、今回の合法解を確保してから使う。
                if constexpr (mode == Mode::first || mode == Mode::best) {
                    if (size > 1 && (mode == Mode::best || hint_count)) {
                        for (int n = nodes_[col].down; n != col; n = nodes_[n].down) {
                            if (size >= 256 && timer.tick(1)) { result.stop = Stop::time_limit; return false; }
                            const int r = nodes_[n].row;
                            if (rows_[r].hinted && !result.best) { start = n; break; }
                            if constexpr (mode == Mode::best)
                                if ((priority_.empty() || !result.best)
                                        ? rows_[r].loss < rows_[nodes_[start].row].loss
                                        : priority_[r] > priority_[nodes_[start].row]) start = n;
                        }
                    }
                }
                // 損失最小の行でも改善できない列なら、リンクの更新を丸ごと省ける。
                if constexpr (mode == Mode::best)
                    if (result.best && priority_.empty() && value - rows_[nodes_[start].row].loss <= result.best->score)
                        return true;
                // 上界は子の呼び出し前に判定する。再帰の入口で同じ上界を再検査する必要はない。
                if (!cover(col, timer)) { result.stop = Stop::time_limit; return false; }
                bool complete = true;
                int n = start;
                for (int k = 0; k < size; ++k) {
                    const int r = nodes_[n].row;
                    n = nodes_[n].down;
                    if (n == col) n = nodes_[col].down;
                    Score next;
                    if constexpr (mode == Mode::best || mode == Mode::count)
                        if (size >= 256 && timer.tick(1)) { result.stop = Stop::time_limit; complete = false; break; }
                    if constexpr (mode == Mode::best) {
                        next = value - rows_[r].loss;
                        if (result.best && next <= result.best->score) continue;
                    } else if constexpr (mode == Mode::count) {
                        next = value - rows_[r].primary;
                        // 行幅が混在していても、この1行で完成する枝は更新なしで数えられる。
                        if (next == 0) {
                            if (--output == 0) { complete = false; break; }
                            continue;
                        }
                    } else next = value + rows_[r].score;
                    if (!select(r, col, timer)) { result.stop = Stop::time_limit; complete = false; break; }
                    if constexpr (mode == Mode::count) {
                        Mask rest = remaining;
                        if (entry)
                            for (int j = rows_[r].begin; j < rows_[r].end; ++j) rest[nodes_[j].col - 1] = false;
                        complete = self(self, next, rest);
                    } else {
                        path_.push_back(r);
                        complete = self(self, next);
                        path_.pop_back();
                    }
                    // 中断後に退避した表へ戻る場合、ここから上のリンクを復元する必要はない。
                    if constexpr (mode == Mode::count || mode == Mode::first)
                        if (!complete && copied) return false;
                    release(r, rows_[r].end, col);
                    if (!complete) break;
                    if constexpr (mode == Mode::best)
                        if (result.best && value <= result.best->score) break;
                }
                uncover(col);
                if constexpr (mode == Mode::count)
                    if (complete && entry) *entry = {remaining, before - output};
                return complete;
            };
            if constexpr (mode == Mode::best) {
                if (timer.end != Clock::time_point::max() && free_primary >= 30) {
                    // 軽い探索で終わる問題はそのまま返し、難しい問題でも先に合法解を確保する。
                    nodes_left = 256;
                    if (dfs(dfs, bound) || result.stop == Stop::time_limit) return;
                    assert(result.best);
                    const bool reordered = priority_.empty() && rank_rows(timer, priority_);

                    // 単独行を使える表では、最初に全体を新しい順序で探索し、その後は一部を固定して修復する。
                    if (singleton_count_) {
                        std::minstd_rand fallback(123456789);
                        auto& engine = [&]() -> auto& {
                            if constexpr (std::is_same_v<std::remove_cvref_t<RNG>, std::nullptr_t>) return fallback;
                            else return rng;
                        }();
                        std::vector<double> local_rank;
                        const auto fixed_size = path_.size();
                        for (int trial = 0; trial < 4096; ++trial) {
                            Score local_bound = bound;
                            if (trial > 0 || !reordered) {
                                for (int r : result.best->rows) {
                                    if (timer.tick(1)) { result.stop = Stop::time_limit; return; }
                                    if (cols_[nodes_[rows_[r].begin].col].used) continue;
                                    const int release_rate = priority_.empty() ? 6 : (priority_[r] > 0 ? 4 : 7);
                                    if (std::uniform_int_distribution<int>(0, 9)(engine) < release_rate) continue;
                                    if (!select(r, 0, timer)) { result.stop = Stop::time_limit; return; }
                                    path_.push_back(r);
                                    local_bound -= rows_[r].loss;
                                }
                            }
                            // 固定した時点で改善の余地がなければ、順位の再計算も探索も不要。
                            if (local_bound <= result.best->score) {
                                rollback(fixed_size);
                                continue;
                            }
                            // 固定後に残る行の間で競合を再評価し、この近傍の探索順にだけ使う。
                            local_rank.clear();
                            const bool reranked = path_.size() > fixed_size && !priority_.empty()
                                && rank_rows(timer, local_rank, true);
                            if (reranked) priority_.swap(local_rank);
                            nodes_left = 300;
                            const bool complete = dfs(dfs, local_bound);
                            if (reranked) priority_.swap(local_rank);
                            if (complete && path_.size() == fixed_size) return;
                            rollback(fixed_size);
                            if (result.stop == Stop::time_limit || result.best->score >= bound) return;
                        }
                    }
                    nodes_left = -1;
                }
                dfs(dfs, bound);
            } else dfs(dfs, mode == Mode::count ? free_primary : score);
        };
        run_query();
        // 根で加えた固定と禁止を逆順に戻し、次の呼出しで同じ表を使えるようにする。
        if (copied) {
            nodes_.swap(saved_nodes_);
            cols_.swap(saved_cols_);
            path_.clear();
        } else rollback(0);
        while (forbidden_count > 0) {
            const int r = o.forbidden_rows[--forbidden_count];
            for (int n = rows_[r].begin; n < rows_[r].end; ++n) link_node<true>(n);
        }
        for (int r : o.hint_rows.first(hint_count)) rows_[r].hinted = false;
        return result;
    }

public:
    // 必須列・任意列の個数を指定して空の候補表を作る O(列数)
    explicit ExactCover(int primary_count, int secondary_count = 0) : primary_(primary_count) {
        assert(primary_count >= 0 && secondary_count >= 0);
        const int total = primary_count + secondary_count;
        // 列ヘッダと最初の候補行用の容量をまとめて予約する。
        nodes_.reserve(std::size_t(total + 1) * 4);
        rows_.reserve(total);
        cols_.reserve(total + 1);
        for (int c = 0; c <= total; ++c) {
            nodes_.push_back({c, c, c, -1});
            cols_.push_back(c <= primary_ ? Column{c ? c - 1 : primary_, c < primary_ ? c + 1 : 0}
                                          : Column{c, c});
        }
    }
    // 一括登録前に総行数と行長の合計を指定して容量を予約する O(登録済みの行数＋列数＋所属数)
    void reserve(int row_count, int entry_count) {
        assert(row_count >= 0 && entry_count >= 0);
        rows_.reserve(row_count);
        nodes_.reserve(cols_.size() + entry_count);
    }
    // 共通の列 ID を列挙して候補を登録し、行 ID を返す 償却 O(行長)
    int add_row(Ids columns, Score score = 0) { return append(columns, {}, 0, score); }
    // 波括弧で列 ID を列挙して候補を登録する 償却 O(行長)
    int add_row(std::initializer_list<int> columns, Score score = 0) { return add_row(Ids(columns), score); }
    // 必須列と任意列をそれぞれ0始まりで指定し、行 ID を返す 償却 O(行長)
    template<class P = std::initializer_list<int>, class S = std::initializer_list<int>>
    int add_row_with_resources(const P& primary, const S& resources, Score score = 0) {
        return append(Ids(primary), Ids(resources), primary_, score);
    }
    // 行の得点を変更する O(1)、列価格を再利用できない場合は次回の最大化で再計算
    void set_score(int row, Score score) {
        assert(row >= 0 && row < static_cast<int>(rows_.size()));
        auto& r = rows_[row];
        if (r.score == score) return;
        // 既存の列価格で値上げを吸収できれば、価格の証明はそのまま使える。
        if (!dirty_ && r.score < score && score <= r.score + r.loss) {
            r.loss = (r.score + r.loss) - score;
            priority_.clear();
        } else dirty_ = true;
        r.score = score;
    }
    // 完全被覆を1つ探す O(探索で調べた列・所属要素の延べ数＋準備・出力)
    Result find_one(const Options& o = defaults()) { return run<Mode::first>(o, nullptr, nullptr); }
    // 指定した乱数生成器を使って完全被覆を1つ探す O(探索量＋準備・出力)
    template<std::uniform_random_bit_generator G>
    Result find_one(const Options& o, G& rng) { return run<Mode::first>(o, RandomRef<G>{rng}, nullptr); }
    // 合計得点を最大化し、期限時は発見済みの最良解を返す O(探索量＋準備・出力)
    Result maximize(const Options& o = defaults()) { return run<Mode::best>(o, nullptr, nullptr); }
    // 指定した乱数生成器を使って最大化する O(探索量＋準備・出力)
    template<std::uniform_random_bit_generator G>
    Result maximize(const Options& o, G& rng) { return run<Mode::best>(o, RandomRef<G>{rng}, nullptr); }
    // 各完全被覆を1回訪問し、訪問者が false を返すと終了する O(探索量＋準備・訪問)
    template<class Visitor>
    Stop enumerate(Visitor&& visitor, const Options& o = defaults()) {
        return run<Mode::all>(o, nullptr, visitor).stop;
    }
    // 完全被覆を指定件数まで数える O(打ち切りまでの探索量＋準備)
    CountResult count_up_to(int limit, const Options& o = defaults()) {
        assert(limit >= 1);
        int remaining = limit;
        const auto stop = run<Mode::count>(o, nullptr, remaining).stop;
        return {limit - remaining, remaining ? stop : Stop::limit_reached};
    }
};

#if __INCLUDE_LEVEL__ == 0

// ヘッダを単独でコンパイルした場合だけ実行する。
int main() {
    using EC = ExactCover;
    using Stop = EC::Stop;
    using Score = std::int64_t;
    using Ids = std::span<const int>;
    using Clock = std::chrono::steady_clock;
    auto check = [](bool ok, std::source_location where = std::source_location::current()) {
        if (!ok) { std::cerr << "test failed at line " << where.line() << '\n'; std::abort(); }
    };

    // 空解、候補がない列、同じ所属を持つ別の行、上限ちょうどでの停止を区別する。
    EC empty(0, 2), missing(1);
    check(empty.maximize().best->rows.empty());
    check(empty.find_one().best->score == 0);
    check(empty.count_up_to(1).stop == Stop::limit_reached);
    const auto empty_count = empty.count_up_to(2);
    check(empty_count.count == 1 && empty_count.stop == Stop::exhausted);
    check(!missing.find_one().best && missing.maximize().stop == Stop::exhausted);
    EC duplicated(1, 1);
    const int one[] = {0};
    duplicated.add_row_with_resources({0}, one, -4);
    duplicated.add_row_with_resources(one, std::array{0}, -4);
    const auto duplicate_count = duplicated.count_up_to(2);
    check(duplicate_count.count == 2 && duplicate_count.stop == Stop::limit_reached);
    check(duplicated.maximize().best->score == -4);

    // 結果をそのまま連結でき、空解・解未取得・中断時の暫定解を区別できる。
    {
        auto render = [&](const auto& value) {
            std::ostringstream os;
            check(&(os << value) == &os);
            return os.str();
        };
        check(render(empty.maximize()) == "stop=exhausted, best={score=0, rows=[]}");
        check(render(missing.find_one()) == "stop=exhausted, best=none");
        check(render(duplicated.find_one()) == "stop=first_solution, best={score=-4, rows=[0]}");
        check(render(duplicated.maximize({.time_limit_us = 0})) == "stop=time_limit, best=none");
        check(render(duplicate_count) == "stop=limit_reached, count=2");
        check(render(missing.count_up_to(2)) == "stop=exhausted, count=0");
        check(render(empty.enumerate([](Ids, Score) { return false; })) == "visitor_stop");
        const EC::Result timed{Stop::time_limit, EC::Solution{{1}, -4}};
        std::ostringstream log;
        log << timed << " / " << *timed.best;
        check(log.str() == "stop=time_limit, best={score=-4, rows=[1]} / score=-4, rows=[1]");

        // ちょうど20件では省略せず、21件以上は先頭20件と総数だけを表示する。
        EC::Solution sample{std::vector<int>(20), 123};
        std::iota(sample.rows.begin(), sample.rows.end(), 0);
        const std::string prefix = "score=123, rows=[0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19";
        check(render(sample) == prefix + "]");
        sample.rows.push_back(99);
        check(render(sample) == prefix + ", ...] (21 total)");
        sample.rows.resize(10000, 99);
        check(render(EC::Result{Stop::exhausted, sample}) == "stop=exhausted, best={" + prefix + ", ...] (10000 total)}");
    }

    // 最後の候補の一括計数。固定行が使った設備の除外と、同じ所属を持つ別行を確認する。
    EC ending(4, 2);
    const int fixed_pair = ending.add_row({0, 1, 4});
    ending.add_row({2, 3, 4});
    ending.add_row({2, 3, 5});
    const int duplicate = ending.add_row({2, 3, 5});
    EC::Options tail{.required_rows = std::span(&fixed_pair, 1)};
    check(ending.count_up_to(2, tail).stop == Stop::limit_reached);
    check(ending.count_up_to(3, tail).count == 2);
    tail.forbidden_rows = std::span(&duplicate, 1);
    check(ending.count_up_to(2, tail).count == 1);
    ending.add_row({2});
    ending.add_row({3});
    const auto mixed = ending.count_up_to(3, tail);
    check(mixed.stop == Stop::exhausted && mixed.count == 2);

    // 2列の選択肢の積が int の範囲を超えても、最後の加算は指定上限で止まる。
    EC many(2);
    constexpr int copies = 46341, cap = std::numeric_limits<int>::max();
    for (int i = 0; i < copies; ++i) {
        many.add_row({0});
        many.add_row({1});
    }
    const auto saturated = many.count_up_to(cap);
    check(saturated.count == cap && saturated.stop == Stop::limit_reached);
    const int banned_copy = 0;
    const auto below = many.count_up_to(cap, {.forbidden_rows = std::span(&banned_copy, 1)});
    check(below.count == (copies - 1) * copies && below.stop == Stop::exhausted);

    // 先頭の列・途中の必須列・末尾の任意列だけが競合する場合と、禁止行の連続削除を確認する。
    EC overlaps(4, 2);
    const int anchor = overlaps.add_row({4, 0, 1}, 10);
    const int head = overlaps.add_row({4, 2}, 20);
    const int middle = overlaps.add_row({2, 1, 5}, 30);
    const int last = overlaps.add_row({2, 4}, 40);
    const int free_row = overlaps.add_row({2, 5}, 1);
    const int final_row = overlaps.add_row({3}, 2);
    for (int clash : {head, middle, last}) {
        for (auto locked : {std::array{anchor, clash}, std::array{clash, anchor}}) {
            const EC::Options q{.required_rows = locked};
            check(!overlaps.find_one(q).best && !overlaps.maximize(q).best);
            check(overlaps.count_up_to(1, q).count == 0);
        }
    }
    const std::array all_rows = {anchor, free_row, final_row};
    const std::array excluded = {last, middle, head, free_row};
    EC::Options must_use{.required_rows = all_rows, .forbidden_rows = excluded};
    check(!overlaps.find_one(must_use).best);
    must_use.forbidden_rows = must_use.forbidden_rows.first(3);
    check(overlaps.maximize(must_use).best->score == 13);
    check(overlaps.count_up_to(2).count == 1);

    // 元の列価格内の値上げ、上界を超える値上げ、値下げ、古いヒントからの再最適化。
    EC repriced(2);
    repriced.add_row({0}, 3);
    repriced.add_row({1}, 5);
    const int pair_row = repriced.add_row({0, 1}, -5);
    const auto incumbent = repriced.maximize();
    EC::Options old_solution{.hint_rows = incumbent.best->rows};
    for (int price : {0, 7, 8, 9, -6, 8}) {
        repriced.set_score(pair_row, price);
        const auto opt = repriced.maximize(old_solution);
        check(opt.stop == Stop::exhausted && opt.best->score == std::max(price, 8));
    }

    // 64ビット境界、メモの対象上限、その直後。任意列だけ使用状況の異なる枝を含む。
    for (int total : {63, 64, 65, 127, 128, 129}) {
        const int p = total - 2;
        EC many_fixed(p, 2);
        many_fixed.reserve(p + 20, p + 40);
        std::vector<int> pin, exclude;
        for (int i = 0; i < p - 6; ++i) pin.push_back(many_fixed.add_row({i}));
        for (int i = p - 6; i < p; ++i) {
            many_fixed.add_row({i});
            many_fixed.add_row({i});
            const int id = many_fixed.add_row({i, p});
            many_fixed.add_row({p + 1, i});
            if (i % 3 == 0) exclude.push_back(id);
        }
        for (int turn = 0; turn < 5; ++turn) {
            EC::Options q{.required_rows = pin};
            if (turn % 2) q.forbidden_rows = exclude;
            int actual = 0;
            check(many_fixed.enumerate([&](Ids, Score) { ++actual; return true; }, q) == Stop::exhausted);
            // 6列で設備を使う行が0、1、2本の場合を独立に数える。
            if (turn % 2 == 0) check(actual == 64 + 12 * 32 + 30 * 16);
            for (int limit : {1, 63, 64, 65, actual, actual + 1}) {
                const auto cnt = many_fixed.count_up_to(limit, q);
                check(cnt.count == std::min(limit, actual));
                check(cnt.stop == (limit <= actual ? Stop::limit_reached : Stop::exhausted));
            }
            check(many_fixed.find_one(q).best.has_value());
        }
        // 退避後の矛盾による中断、再予約と行追加も同じ表で行う。
        pin.push_back(many_fixed.add_row({0}));
        check(!many_fixed.find_one({.required_rows = pin}).best);
        pin.pop_back();
        many_fixed.reserve(p + 50, p + 100);
        many_fixed.add_row({p - 1});
        check(many_fixed.count_up_to(2000, {.required_rows = pin}).count > 928);
    }

    // 禁止行がある最初の呼出しでも列価格は全候補について有効。解放・再採点後も検算する。
    EC restored(3);
    restored.reserve(4, 6);
    const int best_pair = restored.add_row({0, 1}, 50);
    restored.add_row({0, 2}, 44);
    restored.add_row({1}, 5);
    restored.add_row({2}, 4);
    const auto restricted = restored.maximize({.forbidden_rows = std::span(&best_pair, 1)});
    check(restricted.best && restricted.best->score == 49);
    check(restored.maximize().best->score == 54);
    restored.set_score(best_pair, 41);
    check(restored.maximize().best->score == 49);

    // 返却解の独立所有、前解の再採点、設備の禁止、固定した範囲の修復、行の追加。
    EC jobs(3, 1);
    const int ab = jobs.add_row({0, 1}, 9);
    jobs.add_row_with_resources({2}, {0}, 4);
    const int machine = jobs.add_row({3, 0}, 8);
    jobs.add_row_with_resources(std::array{1, 2}, {}, 7);
    jobs.add_row({2}, 2);
    const auto first = jobs.maximize();
    check(first.best && first.best->score == 15);
    const std::array banned = {machine}, fixed = {ab};
    jobs.set_score(ab, 10);
    EC::Options next;
    next.forbidden_rows = banned;
    next.hint_rows = first.best->rows;
    const auto second = jobs.maximize(next);
    check(second.best && second.best->score == 14 && first.best->score == 15);
    next.required_rows = fixed;
    check(jobs.maximize(next).best->score == 14);
    next.required_rows = banned;
    const auto conflict = jobs.find_one(next);
    check(conflict.stop == Stop::exhausted && !conflict.best);
    jobs.set_score(machine, -1);
    check(jobs.find_one({.hint_rows = first.best->rows}).best->score == 6);
    const int newer = jobs.add_row({0, 1, 2}, 17);
    check(jobs.maximize().best->rows == std::vector{newer});

    // 符号付き整数の端に近い得点、割り切れない分配、再計算中の加減算を確認する。
    constexpr Score high = std::numeric_limits<Score>::max();
    EC extreme(3);
    extreme.add_row({2, 0, 1}, high - 5);
    extreme.add_row({1}, -2);
    extreme.add_row({2, 0}, -3);
    check(extreme.maximize().best->score == high - 5);
    extreme.set_score(0, -(high - 5));
    check(extreme.maximize().best->score == -5);
    EC::Options enormous{.time_limit_us = high};
    check(extreme.maximize(enormous).best->score == -5);

    // 期限の早い方を採り、入口で失効なら合法ヒントも採用せず訪問者も呼ばない。
    int calls = 0;
    auto visit = [&](Ids, Score) { ++calls; return true; };
    EC::Options zero{.time_limit_us = 0, .hint_rows = first.best->rows};
    check(jobs.enumerate(visit, zero) == Stop::time_limit && calls == 0);
    check(!jobs.maximize(zero).best && jobs.find_one(zero).stop == Stop::time_limit);
    check(jobs.count_up_to(2, zero).count == 0);
    zero.time_limit_us = high;
    zero.deadline = Clock::now() - std::chrono::microseconds(1);
    check(jobs.count_up_to(2, zero).stop == Stop::time_limit);

    // 9×9 数独を「マス・行と数字・列と数字・ブロックと数字」の4条件に変換する。
    const std::string puzzle =
        "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
    const std::string answer =
        "534678912672195348198342567859761423426853791713924856961537284287419635345286179";
    EC sudoku(324);
    std::vector<int> clues;
    for (int r = 0; r < 9; ++r) for (int c = 0; c < 9; ++c) for (int v = 0; v < 9; ++v) {
        const int id = sudoku.add_row({9*r+c, 81+9*r+v, 162+9*c+v, 243+(r/3*3+c/3)*9+v});
        if (puzzle[9*r+c] == '1'+v) clues.push_back(id);
    }
    EC::Options givens{.required_rows = clues};
    const auto solved = sudoku.find_one(givens);
    std::string board(81, '.');
    check(solved.best.has_value());
    for (int id : solved.best->rows) board[id/9] = static_cast<char>('1'+id%9);
    const auto solutions = sudoku.count_up_to(2, givens);
    check(board == answer && solutions.count == 1 && solutions.stop == Stop::exhausted);
    check(sudoku.count_up_to(2).count == 2);

    // 独自の URBG と標準の URBG。同一 seed と無期限の同一問い合わせは再現できる。
    struct Generator {
        std::minstd_rand g{7};
        int used = 0;
        static constexpr unsigned min() { return 3; }
        static constexpr unsigned max() { return 1002; }
        unsigned operator()() { ++used; return 3u + std::uniform_int_distribution<unsigned>(0, 999)(g); }
    };
    static_assert(std::uniform_random_bit_generator<Generator>);
    Generator gen1, gen2;
    check(duplicated.find_one({}, gen1).best->rows == duplicated.find_one({}, gen2).best->rows);
    check(gen1.used == gen2.used && gen1.used > 0);
    check(duplicated.maximize({}, gen1).best->score == -4);

    // 成分へ渡した乱数生成器の状態を呼出し元が引き継げることと、乱択の再現性。
    EC blocks(32);
    for (int i = 0; i < 32; ++i) { blocks.add_row({i}, 2); blocks.add_row({i}, 2); }
    Generator left, right;
    auto by_parts = blocks.maximize({}, left);
    check(by_parts.stop == Stop::exhausted && by_parts.best->score == 64 && left.used > 0);
    check(blocks.maximize({}, right).best->rows == by_parts.best->rows && left.used == right.used);
    // 全体では部分ヒントでも、独立な成分を覆い切る行はその成分の初期解になる。
    const std::array one_block = {1};
    const auto partial = blocks.maximize({.hint_rows = one_block});
    check(partial.best->score == 64 && std::ranges::find(partial.best->rows, 1) != partial.best->rows.end());

    // 上界に達した前解の再利用。固定・禁止で壊れた解や、得点更新前の証明を使わない。
    EC warm(2, 1);
    const int row_a = warm.add_row({0,2}, 8), row_b = warm.add_row({1}, 4);
    const int both = warm.add_row({0,1}, 10);
    std::array prev = {row_a,row_b};
    check(warm.maximize().best->score == 12);
    check(warm.maximize({.hint_rows = prev}).best->score == 12);
    std::array ban_a = {row_a}, must_both = {both};
    check(warm.maximize({.forbidden_rows = ban_a, .hint_rows = prev}).best->score == 10);
    check(warm.maximize({.required_rows = must_both, .hint_rows = prev}).best->rows == std::vector{both});
    warm.set_score(both, 20);
    check(warm.maximize({.hint_rows = prev}).best->score == 20);
    warm.add_row({0,1,2}, 24);
    check(warm.maximize({.hint_rows = prev}).best->score == 24);

    // ランダムな表の更新と再求解。独立な参照実装は全行の採用・不採用を列挙する。
    std::mt19937 rng(450917);
    auto draw = [&](int n) { return std::uniform_int_distribution<int>(0, n - 1)(rng); };
    for (int test = 0; test < 1500; ++test) {
        const int p = draw(8), s = draw(4);
        EC solver(p, s);
        std::vector<unsigned> covers;
        std::vector<Score> weights;
        std::vector<int> previous;
        for (int turn = 0; turn < 5; ++turn) {
            const int add = p == 0 ? 0 : (turn == 0 ? draw(9) : draw(3));
            for (int k = 0; k < add; ++k) {
                unsigned mask = 1u << draw(p);
                for (int c = 0; c < p+s; ++c) if (draw(6) == 0) mask |= 1u << c;
                std::vector<int> columns, primary, resources;
                for (int c = 0; c < p+s; ++c) if ((mask >> c) & 1u) {
                    columns.push_back(c);
                    if (c < p) primary.push_back(c);
                    else resources.push_back(c-p);
                }
                std::shuffle(columns.begin(), columns.end(), rng);
                const Score value = draw(33) - 16;
                const int id = draw(2) ? solver.add_row(columns, value)
                                       : solver.add_row_with_resources(primary, resources, value);
                check(id == static_cast<int>(covers.size()));
                covers.push_back(mask);
                weights.push_back(value);
            }
            // 行集合の入れ替え・再採点・矛盾するヒントや固定を組み合わせる。
            const int m = static_cast<int>(covers.size());
            if (m && draw(2)) {
                const int r = draw(m);
                weights[r] = draw(31) - 15;
                solver.set_score(r, weights[r]);
            }
            std::vector<int> must, ban, hints;
            unsigned req = 0, no = 0;
            for (int r = 0; r < m; ++r) {
                if (draw(11) == 0) { must.push_back(r); req |= 1u << r; }
                if (draw(11) == 0) { ban.push_back(r); no |= 1u << r; }
                if (draw(4) == 0) hints.push_back(r);
            }
            if (draw(2)) hints = previous;
            EC::Options o{.required_rows = must, .forbidden_rows = ban, .hint_rows = hints};
            using Entry = std::pair<unsigned, Score>;
            std::vector<Entry> oracle, actual;
            const unsigned all = (1u << p) - 1;
            auto subsets = [&](auto&& self, int r, unsigned used, unsigned ids, Score total) -> void {
                if (r == m) {
                    if ((used & all) == all && (ids & req) == req && !(ids & no))
                        oracle.emplace_back(ids, total);
                    return;
                }
                self(self, r+1, used, ids, total);
                if (!(used & covers[r])) self(self, r+1, used | covers[r], ids | (1u << r), total+weights[r]);
            };
            subsets(subsets, 0, 0, 0, 0);
            auto encode = [&](Ids ids) {
                unsigned mask = 0;
                for (int r : ids) {
                    check(r >= 0 && r < m && !(mask & (1u << r)));
                    mask |= 1u << r;
                }
                return mask;
            };
            // 全解・重複・得点を検算してから早期停止と再実行を照合する。
            check(solver.enumerate([&](Ids ids, Score v) {
                actual.emplace_back(encode(ids), v); return true;
            }, o) == Stop::exhausted);
            std::sort(oracle.begin(), oracle.end());
            std::sort(actual.begin(), actual.end());
            check(oracle == actual);
            const int total = static_cast<int>(oracle.size()), limit = 1 + draw(5);
            auto count = solver.count_up_to(limit, o);
            check(count.count == std::min(total, limit));
            check(count.stop == (total >= limit ? Stop::limit_reached : Stop::exhausted));
            check(solver.enumerate([](Ids, Score) { return false; }, o)
                  == (total ? Stop::visitor_stop : Stop::exhausted));
            const auto any = turn % 2 ? solver.find_one(o, rng) : solver.find_one(o);
            const auto best = turn % 2 ? solver.maximize(o) : solver.maximize(o, rng);
            check(any.stop == (total ? Stop::first_solution : Stop::exhausted));
            check(best.stop == Stop::exhausted && bool(best.best) == (total > 0));
            check(bool(any.best) == (total > 0));
            if (total) {
                for (const auto* a : {&any, &best})
                    check(std::binary_search(oracle.begin(), oracle.end(), Entry{encode(a->best->rows), a->best->score}));
                Score optimum = oracle.front().second;
                for (auto [ids, value] : oracle) optimum = std::max(optimum, value);
                check(best.best->score == optimum);
                previous = best.best->rows;
            }
        }
    }

    // 保持した合法解で近傍を作る大きさの問題。固定・禁止とスコア更新を各回独立に検算する。
    EC pairs(40, 1);
    std::vector<int> initial;
    for (int i = 0; i < 40; ++i) initial.push_back(pairs.add_row({i}, 0));
    for (int i = 0; i < 40; i += 2) { pairs.add_row({i, i+1}, 10); pairs.add_row({i, i+1, 40}, 11); }
    for (int i = 0; i < 40; ++i) pairs.add_row({i, (i+1)%40}, -20);
    EC::Options opts{.time_limit_us = 5'000, .hint_rows = initial};
    for (int i = 0; i < 4; ++i) {
        auto value = pairs.maximize(opts, rng);
        if (value.best) {
            check(value.best->score >= 0 && value.best->score <= 201);
            if (value.stop == Stop::exhausted) check(value.best->score == 201);
        } else check(value.stop == Stop::time_limit);
    }
    // すべてのペアに素点の行を固定すると最適値を素早く証明できる。
    std::vector<int> pair_ids;
    for (int i = 0; i < 20; ++i) pair_ids.push_back(40+2*i);
    check(pairs.maximize({.required_rows = pair_ids}).best->score == 200);
    // 離れた必須列が同じ設備を使う場合は同一成分。任意列が行の先頭でも正しく再構成する。
    EC bridged(42, 2);
    std::vector<int> skips;
    for (int i = 0; i < 42; ++i) skips.push_back(bridged.add_row({i}));
    const int low = bridged.add_row({42, 0}, 11), high_row = bridged.add_row({42, 20}, 13);
    const int independent = bridged.add_row({43, 1, 2}, 4);
    check(bridged.maximize().best->score == 17);
    const std::array force_low = {low}, ban_high = {high_row};
    const std::array impossible = {0, low};
    check(bridged.maximize({.required_rows = force_low, .hint_rows = skips}).best->score == 15);
    check(bridged.maximize({.forbidden_rows = ban_high}).best->score == 15);
    check(!bridged.maximize({.required_rows = impossible}).best);
    const std::array never_cover = {skips.back()};
    check(!bridged.maximize({.forbidden_rows = never_cover, .hint_rows = skips}).best);
    bridged.set_score(independent, -9);
    check(bridged.maximize().best->score == 13);

    // 必須列と任意列の合計が成分分解の上限ちょうどの場合と、1列超える場合。
    // 行の途中から環状リンクをたどり、離れた必須列と共有設備の競合を検出する。
    for (int width : {19, 20}) {
        EC chain(40, 1);
        std::vector<int> cols;
        for (int i = 0; i < 40; ++i) chain.add_row({i}, 1);
        for (int i = width - 2; i >= 0; --i) cols.push_back(i);
        cols.insert(cols.begin() + 2, 40);
        const int large = chain.add_row(cols, 100);
        const int other = chain.add_row({40, width - 1}, 75);
        auto opt = chain.maximize();
        check(opt.stop == Stop::exhausted && opt.best && opt.best->score == 100 + 41 - width);
        auto replaced = chain.maximize({.forbidden_rows = std::span(&large, 1), .hint_rows = opt.best->rows});
        check(replaced.best && replaced.best->score == 114);
        const std::array collide = {other, large};
        check(!chain.maximize({.required_rows = collide}).best);
        check(chain.maximize().best->score == opt.best->score);
    }

    // 退避中に初解や件数上限で打ち切っても、次の問い合わせには固定も探索途中の選択も残らない。
    EC reuse(8);
    std::vector<int> pins;
    for (int i = 0; i < 8; ++i) {
        const int id = reuse.add_row({i}, 1);
        if (i < 2) pins.push_back(id);
        reuse.add_row({i}, 3);
    }
    EC::Options locked{.required_rows = pins};
    check(reuse.find_one(locked).best.has_value());
    check(reuse.count_up_to(64, locked).stop == Stop::limit_reached);
    check(reuse.find_one(locked).best.has_value());
    check(reuse.count_up_to(65, locked).count == 64);
    check(reuse.maximize().best->score == 24);
    check(reuse.count_up_to(300).count == 256);

    // 36個の必須列を6成分に分け、成分ごとの全探索を合成した独立な最適値と比較する。
    // 修復の途中で止まった場合も、返却した行を元の列に展開し直して検算する。
    for (int trial = 0; trial < 48; ++trial) {
        EC grouped(36);
        std::vector<std::uint64_t> masks;
        std::vector<int> values, start;
        Score expected = 0;
        for (int group = 0; group < 6; ++group) {
            std::array<int, 64> dp;
            dp.fill(-10000);
            dp[0] = 0;
            for (int k = 0; k < 20; ++k) {
                const int mask = k < 6 ? 1 << k : 1 + draw(63);
                const int value = k < 6 ? -1 : draw(41) - 10;
                std::vector<int> cells;
                for (int j = 0; j < 6; ++j) if ((mask >> j) & 1) cells.push_back(6*group+j);
                const int row = grouped.add_row(cells, value);
                if (k < 6) start.push_back(row);
                masks.push_back(static_cast<std::uint64_t>(mask) << (6*group));
                values.push_back(value);
                for (int used = 63; used >= 0; --used)
                    if (!(used & mask) && dp[used] > -10000)
                        dp[used | mask] = std::max(dp[used | mask], dp[used] + value);
            }
            expected += dp.back();
        }
        EC::Options query{.time_limit_us = 3'000, .hint_rows = start};
        check(grouped.maximize().best->score == expected);
        const auto found = trial % 2 ? grouped.maximize(query, rng) : grouped.maximize(query);
        if (!found.best) { check(found.stop == Stop::time_limit); continue; }
        std::uint64_t used = 0;
        Score score = 0;
        for (int r : found.best->rows) {
            check(r >= 0 && r < static_cast<int>(masks.size()) && !(used & masks[r]));
            used |= masks[r];
            score += values[r];
        }
        check(used == (std::uint64_t{1} << 36) - 1 && score == found.best->score);
        check(score <= expected && score >= -36);
        if (found.stop == Stop::exhausted) check(score == expected);
        check(grouped.find_one({.required_rows = start}).best->score == -36);
    }
    // 13必須列＋共用設備の独立成分。連続する1～3マスを埋める選択を位置と設備使用のDPで検算する。
    // 連結版では全体の優先度と近傍内の優先度を使い、列が行の先頭・末尾にある場合を含める。
    for (bool separate : {false, true}) {
        const int width = separate ? 13 : 52, groups = 52 / width;
        EC strip(52, groups);
        struct Piece { int start, length, group; bool equipment; int value; };
        std::vector<Piece> pieces;
        std::vector<int> singles, blocked_pieces;
        std::vector<std::vector<int>> by_start(52);
        for (int i = 0; i < 52; ++i) for (int k = 0; k < 8; ++k) {
            const int g = i / width, len = 1 + (k % 3);
            if (i % width + len > width) continue;
            const bool resource = k % 4 == 3;
            std::vector<int> cells;
            if (resource) cells.push_back(52+g);
            for (int j = 0; j < len; ++j) cells.push_back(i+j);
            if ((i+k) % 2) std::reverse(cells.begin(), cells.end());
            const int value = k == 0 ? -6 : draw(45)-12;
            const int id = strip.add_row(cells, value);
            if (k == 0) singles.push_back(id);
            if (k == 4 && i % 7 == 0) blocked_pieces.push_back(id);
            by_start[i].push_back(id);
            pieces.push_back({i, len, g, resource, value});
        }
        std::vector<int> hint = singles;
        const std::array force = {singles[0]};
        for (int turn = 0; turn < 3; ++turn) {
            const int change = by_start[5][1];
            strip.set_score(change, pieces[change].value += 11);
            int optimum = 0;
            for (int g = 0; g < groups; ++g) {
                std::vector<std::array<int, 2>> dp(width+1, {-100000, -100000});
                dp[0][0] = 0;
                for (int j = 0; j < width; ++j) for (int id : by_start[g*width+j]) {
                    if ((g == 0 && j == 0 && id != force[0]) ||
                        std::find(blocked_pieces.begin(), blocked_pieces.end(), id) != blocked_pieces.end()) continue;
                    const auto& p = pieces[id];
                    for (int used = 0; used + p.equipment <= 1; ++used) {
                        auto& out = dp[j+p.length][used+p.equipment];
                        out = std::max(out, dp[j][used]+p.value);
                    }
                }
                optimum += std::max(dp.back()[0], dp.back()[1]);
            }
            EC::Options query{.time_limit_us = 12'000, .required_rows = force, .forbidden_rows = blocked_pieces,
                              .hint_rows = hint};
            auto got = strip.maximize(query, rng);
            if (got.best) {
                std::vector<int> hits(52+groups);
                int score = 0;
                for (int id : got.best->rows) {
                    const auto& p = pieces.at(id);
                    for (int j = p.start; j < p.start+p.length; ++j) check(++hits[j] == 1);
                    if (p.equipment) check(++hits[52+p.group] == 1);
                    check(std::find(blocked_pieces.begin(), blocked_pieces.end(), id) == blocked_pieces.end());
                    score += p.value;
                }
                check(std::count(hits.begin(), hits.begin()+52, 1) == 52);
                check(std::ranges::find(got.best->rows, force[0]) != got.best->rows.end());
                check(score == got.best->score && score <= optimum && (got.stop != Stop::exhausted || score == optimum));
                hint = got.best->rows;
            } else check(got.stop == Stop::time_limit);
            if (separate) {
                query.time_limit_us = -1;
                query.hint_rows = hint;
                const auto exact = strip.maximize(query);
                check(exact.stop == Stop::exhausted && exact.best && exact.best->score == optimum);
            }
        }
    }

    // 左右16項目ずつの割当。2^53を超える行得点のわずかな差も、最適値は整数で一致する。
    {
        constexpr int side = 16;
        constexpr Score offset = Score{1} << 54;
        EC assignment(2 * side);
        std::vector<int> columns, initial_rows;
        std::vector<Score> weights;
        auto add = [&](int left_id, int right_id, int bonus) {
            const int r = assignment.add_row({left_id, side + right_id}, offset + bonus);
            columns.push_back(right_id);
            weights.push_back(offset + bonus);
            return r;
        };
        std::vector<std::vector<int>> choices(side);
        for (int i = 0; i < side; ++i) {
            for (int j : {0, 1, 3, 7}) {
                const int r = add(i, (i+j) % side, (37*i + 11*j + 13*i*j) % 47 - 21);
                choices[i].push_back(r);
                if (j == 0) initial_rows.push_back(r);
            }
        }
        // 変更、禁止、固定を独立なビット集合DPにも反映し、予算を使った直後に同じ表を解き直す。
        for (int turn = 0; turn < 4; ++turn) {
            if (turn == 1) {
                const int r = choices[2][1];
                assignment.set_score(r, weights[r] += 39);
            }
            if (turn == 2) choices[3].push_back(add(3, 1, 53));
            const int ban_id = turn == 2 ? initial_rows[3] : -1;
            const int fixed_id = turn == 3 ? initial_rows[1] : -1;
            std::vector<int> bans, fixes;
            if (ban_id >= 0) bans.push_back(ban_id);
            if (fixed_id >= 0) fixes.push_back(fixed_id);
            const auto floor = std::numeric_limits<Score>::lowest();
            std::vector<Score> dp(1u << side, floor);
            dp[0] = 0;
            for (unsigned mask = 0; mask + 1 < dp.size(); ++mask) {
                if (dp[mask] == floor) continue;
                const int i = std::popcount(mask);
                for (int r : choices[i]) {
                    const unsigned bit = 1u << columns[r];
                    if (r == ban_id || (fixed_id >= 0 && i == 1 && r != fixed_id) || (mask & bit)) continue;
                    dp[mask | bit] = std::max(dp[mask | bit], dp[mask] + weights[r]);
                }
            }
            EC::Options query{.time_limit_us = 10'000, .required_rows = fixes,
                              .forbidden_rows = bans, .hint_rows = initial_rows};
            const auto check_rows = [&](const EC::Solution& sol) {
                unsigned left_seen = 0, right_seen = 0;
                Score total = 0;
                for (int r : sol.rows) {
                    const int left_id = r < 4*side ? r/4 : 3;
                    const unsigned a = 1u << left_id, b = 1u << columns.at(r);
                    check(r != ban_id && !(a & left_seen) && !(b & right_seen));
                    if (fixed_id >= 0 && left_id == 1) check(r == fixed_id);
                    left_seen |= a;
                    right_seen |= b;
                    total += weights.at(r);
                }
                check(left_seen == (1u << side) - 1 && right_seen == left_seen && total == sol.score);
            };
            const auto timed = assignment.maximize(query, rng);
            if (timed.best) {
                check_rows(*timed.best);
                check(timed.best->score <= dp.back());
                if (timed.stop == Stop::exhausted) check(timed.best->score == dp.back());
            } else check(timed.stop == Stop::time_limit);
            query.time_limit_us = -1;
            const auto exact = assignment.maximize(query);
            check(exact.stop == Stop::exhausted && exact.best && exact.best->score == dp.back());
            check_rows(*exact.best);
        }
    }
    std::cout << "ExactCover tests passed (7500 randomized queries and scenario tests)\n";
}
#endif
