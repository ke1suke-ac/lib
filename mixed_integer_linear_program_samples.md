# 混合整数線形計画（MILP）サンプルコード集

「選ぶか」「何個にするか」「何kgにするか」を一つの計画として決めたいときのC++20用サンプル集。第1章は問題の読み方、第2章はAPIを引くためのリファレンス、第3章はそれぞれ単独で実行できる21の例である。

## 1. 何を解くライブラリか？

### 1.1 決める値と、先にわかっている値

出店のためにジュースを10.5kg用意したい。4kg入りの箱は1箱5で、3箱まで買える。量り売りは1kgあたり3で、10.5kgまで買える。買い過ぎも不足も許されない。必要量・単価・在庫は先にわかっている。**これから決めるのは箱を何個買うか、量り売りを何kg買うか**である。

箱数を $b$、量り売りのkg数を $q$ とする。箱は0、1、2、3のどれか。量り売りには2.5のような小数も使える。総量をちょうど合わせる条件を式にすると $4b+q=10.5$。払う金額は $5b+3q$ となる。

| 箱数 $b$ | 必要な量り売り $q$ | 費用 | この案の意味 |
|---:|---:|---:|---|
| 0 | 10.5kg | 31.5 | 全量を量り売りで買う |
| 1 | 6.5kg | 24.5 | 箱の分だけ量り売りを減らす |
| 2 | 2.5kg | 17.5 | 費用が最も小さい |
| 3 | −1.5kg | — | 箱だけで12kgあり、注文を超える |

守る条件を**制約**、条件を全て守る案を**実行可能解**と呼ぶ。この例では、実行可能な案の中から費用が最も小さいものを求める。比較に使う費用の式が**目的関数**、その値が最も良い案が**最適解**である。

### 1.2 一般の目的関数

$$z=c_ {0}+\sum_ {j=1}^{n}c_ {j}x_ {j}$$

| 記号 | 意味 |
|---|---|
| $n$ | 決めたい値の個数。ジュースなら箱数と量り売りの量の2個 |
| $j$ | 数式の中で変数を指す番号。1から $n$ まで動く |
| $x_ {j}$ | $j$ 番目に決める値。例では $x_ {1}=b$、$x_ {2}=q$ |
| $c_ {j}$ | その変数を1だけ増やすと目的値がいくつ増えるか。例では箱単価5とkg単価3 |
| $c_ {0}$ | どの案にも一度だけ加わる共通の定数。例では0。全注文に一律の送料が付く場合などに使う |
| $\sum$ | 番号を順に変えながら、各「係数×変数」を全て足す記号 |
| $z$ | 案全体の得点または費用。利益・人数などは最大、支出・誤差などは最小にする |

使える変数は三種類ある。**二値**は採否の0と1、**一般整数**は箱数や人数、**連続**はkgや時間のように端数を許す量を表す。制約にも一定の係数を掛けた和を使い、「以下」「以上」「一致」「上下限の間」を指定できる。これが混合整数線形計画（Mixed-Integer Linear Programming、MILP）が扱う問題である。全変数を整数や連続だけにしてもよい。未知量どうしの積はそのまま式に書けないが、一方が0か1で他方に上限がある場合などは、別の変数と線形の制約で表現できる。例3.21がその一例である。

## 2. APIリファレンス

使用する本体と依存ヘッダを同じディレクトリに置き、C++から本体をインクルードする。[mixed_integer_linear_program_v08.hpp](mixed_integer_linear_program_v08.hpp) ／ [linear_program_v14.hpp](linear_program_v14.hpp)

以下の `M` は `mixed_integer_linear_programming::MixedIntegerLinearProgram` の別名。表の引数名はコードで読み替えやすいよう統一した。`=` に続く値は引数を省略したときの値で、`=` のない引数は指定が必要。戻り値の `void` は、操作がモデルに反映され、呼び出し式から受け取る値がないことを表す。

### 2.1 変数ID、制約の行ID、式の渡し方

- **変数ID**は変数を追加した順の整数で、0から始まる。種類の違う変数も通し番号になる。数学の説明で1番目と書いた変数は、コードではID 0。IDを変数の値として使わず、求解結果の `x[id]` から読む。
- **行ID**は制約を追加した順に0から付く別の番号。`set_rhs` などの行の編集に使う。
- **疎形式**は、変数が現れる項だけを並べる。`{{a, 3}, {b, -2}}` なら「3倍のaから2倍のbを引く」。`std::vector<M::Term>` や `std::array<M::Term, N>` でも渡せる。省略したIDの係数は0、重複するIDの係数は加算、空の項列は値0の式になる。
- **密形式**は、全変数の係数をID順に並べた `std::vector<double>`、`std::array<int, N>` など。長さはその時点の全変数数ちょうど。使わない変数には0を入れる。`bool` を除く算術型の値を `double` として扱う。`std::array{3., -2.}` と書けば二変数の密形式である。
- 以下の `t` はどちらの形式でもよい。係数は有限の正数・0・負数。上下限では `-M::inf` が下限なし、`M::inf` が上限なしを表す。数の範囲を指定するときは `lo <= hi`、下限に正の無限大は使わず、上限に負の無限大は使わない。

### 2.2 モデルと変数

| 呼び出しまたは定数 | 引数・取り得る値・既定値 | 効果・戻り値 |
|---|---|---|
| `M p(n = 0)` | `n` は0以上の `int`。引数なしは0 | 既に `n` 個の非負連続変数を持つモデルを構築。各上限は `M::inf`。初期の行数は0、目的は最小化向きの定数0 |
| `add_binary()` | 引数なし | 0または1を選ぶ変数を一つ追加し、そのIDを `int` で返す |
| `add_integer(lo = 0, hi = M::inf)` | 上下限は `double`。有限な端の絶対値は $2^{53}$ 以下 | 下限を切り上げ、上限を切り下げた範囲の整数を許す。戻り値は新しい変数ID |
| `add_var(lo = 0, hi = M::inf)` | 上下限は `double`。負の範囲や両側無制限も可 | 両端を含む範囲の連続変数を追加。戻り値は新しい変数ID |
| `set_var_bounds(j, lo, hi)` | `j` は既存の変数ID。二つの `double` は新しい上下限。整数・二値では有限端の絶対値は $2^{53}$ 以下 | 指定範囲に置き換えて `void`。変数の種類は維持し、二値なら0・1だけを残す。`lo == hi` で一点に固定できる |
| `M::inf` | `static constexpr double` の正の無限大 | 変数・行の片側または両側を無制限にするための定数 |

例えば一般整数の範囲 `[0.2, 2.8]` に残る値は1と2。`[0.2, 0.8]` は上下限の指定としては正しいが、整数が一つもないためモデルは `Infeasible` になる。モデルは値としてコピーできる。別の制約を長く保持する場合は `M other = p;` と書き、`other` に追加・編集する。大きなモデルや進行中の探索をコピーすると、その状態を複製する費用も掛かる。

### 2.3 制約を追加・編集する

一つの制約を「一行」と数える。追加メソッドは全て新しい行IDを `int` で返す。編集メソッドの戻り値は全て `void`。この表の引数に既定値はない。`lo`、`hi`、`rhs` は `double` である。

| メソッド | 引数と意味 |
|---|---|
| `add_row(t, lo, hi)` | 式 `t` の値を下限 `lo` 以上、上限 `hi` 以下にする。両端を含む |
| `add_le(t, rhs)` | 式の値を右辺 `rhs` 以下にする。右辺は有限値または `M::inf` |
| `add_ge(t, rhs)` | 式の値を右辺 `rhs` 以上にする。右辺は有限値または `-M::inf` |
| `add_eq(t, rhs)` | 式の値を有限の右辺 `rhs` と一致させる |
| `add_sum(ids, lo, hi)` | `ids` は既存の変数IDの列。全て係数1で足し、上下限を課す。重複はその回数だけ足し、空なら合計0。全ての変数の種類で使用可 |
| `set_rhs(i, rhs)` | `i` は既存の片側制約または等式の行ID。有限の新しい右辺 `rhs` に変更。例として「以上」なら下限、等式なら両端が変わる。異なる有限の上下限を持つ行や両側無制限の行には `set_row_bounds` を使う |
| `set_row_bounds(i, lo, hi)` | 行 `i` の両端を置き換える。等式を範囲にしたり、片側の上限を外したりできる |
| `set_row_terms(i, t)` | 行 `i` の左辺の係数全体を新しい式 `t` に置き換え、既存の上下限を使い続ける。疎形式で省いた項の係数は0になる |

### 2.4 目的関数を設定する

全て `void`。`offset` と各係数は有限の `double` で、負値も使える。

| メソッド | 引数・既定値と効果 |
|---|---|
| `maximize(t, offset = 0)` | 目的を「式 `t` ＋ 共通定数 `offset`」の最大化に設定し、直前の目的全体を置き換える |
| `minimize(t, offset = 0)` | 同じ形式で最小化に設定する。省略した共通定数は0 |
| `set_objective_coefficient(j, c)` | 既存の変数ID `j` の目的係数だけを有限値 `c` に設定する。両引数とも必須 |
| `set_objective_offset(offset)` | 必須の共通定数に置き換える。元の値に加算する操作ではない。案の順位は同じで、目的値と取得できた境界の表示値が移動する |

全案に掛かる手数料は `offset` に入れる。設備を使う場合だけ掛かる費用は、例3.6のように「使うか」を表す変数の係数に入れる。

### 2.5 解を登録する・全体または一部を解く

`opt` の型は `M::Options`。引数列が `opt = {}` で終わる形では設定を省略できる。`rng` 付きの形を使うときは、既定の設定でも `{}` を明示する。

| メソッド | 引数・使い方 | 戻り値 |
|---|---|---|
| `offer_solution(x)` | `x` は `std::span<const double>` に渡せる `vector<double>` や `array<double, N>` など。全変数分の有限な値をID順に指定。整数・二値成分は許容範囲内の整数値そのものを使う | `bool`。元モデルで検査に通れば `true`。長さ・整数性・制約等が合わなければ `false`。`true` は、既存の最良案を更新した場合にも、既存案の方が良かった場合にも返る |
| `solve(opt = {})` | 元モデルを指定時間内で解く。未編集なら中断した全体求解を続ける | `M::Result`。元モデルに対する結果 |
| `solve(opt, rng)` | 同じ全体求解。`rng` は下記の乱数生成器への参照 | `M::Result` |
| `solve_fixed(fixes, opt = {})` | `fixes` は `M::Fix` の列。列挙した整数・二値だけを整数値に固定し、ほかの変数を元の範囲で選ぶ。空列も可 | `M::Result`。固定条件下の結果 |
| `solve_fixed(fixes, opt, rng)` | 上と同じ固定・設定に乱数生成器を渡す | `M::Result` |
| `solve_near(center, free_ids, opt = {})` | `center` は全変数分の `std::span<const double>`。`free_ids` は自由にする整数・二値のID列。**列にない整数**を中心値に固定し、列にある整数と**全ての連続変数**を選び直す | `M::Result`。その局所範囲での結果 |
| `solve_near(center, free_ids, opt, rng)` | 同じ中心・自由ID・設定に乱数生成器を渡す | `M::Result` |

固定する値は絶対値 $2^{53}$ 以下。`solve_fixed` で同一IDを同じ値に固定する重複は有効。異なる値への二重固定や、変数の範囲にない整数値への固定は `Infeasible` になる。連続変数IDは `fixes` や `free_ids` に指定できない。`solve_near` で実際に固定される中心成分は、有限かつ表現範囲内の整数値でなければならない。自由な整数と連続変数の中心成分は読まない。`free_ids` が空なら全整数を固定し、全整数のIDを渡せば元問題に戻る。「近く」に距離や変更個数の上限は付かない。

`rng` は `std::uniform_random_bit_generator` に適合する生成器（例 `std::mt19937`）。既定で生成器を渡す必要はない。求解手順自体は決定的で、三つの `rng` 付きオーバーロードは生成器を消費しない。例3.17では呼び出し側で、どの設備を自由にするかを抽選している。

**再利用の範囲。** 整数モデルでは、全体探索を中断して同じモデルの `solve` を呼ぶと続きを進められる。行、変数域、目的係数に実質的な変更があれば探索を作り直し、以前の候補を新条件で検算する。編集直後に時間ゼロで読むと、未検算の解は返らないことがある。目的定数だけの編集や、同一と確認できる再設定では探索を引き継ぐ。局所求解で得た候補は元モデルでも検査される。固定で実際に範囲を狭めた局所探索の途中経過は、次の局所呼び出しへは継続しない。全整数を固定して続けて解く場合には直前の連続計算の状態を再利用できる。固定しても範囲が変わらないときは元モデルの求解として扱う。

### 2.6 公開型とフィールド

次の型は `M::型名` と書ける。`Term` と `Fix` は、用途に合わせて各欄を指定して作る小さな値型。`Result` と `Solution` のフィールドは求解結果であり、呼び出し側が指定する既定値はない。

| 型・定数 | フィールド・演算 | 意味・既定値 |
|---|---|---|
| `M::Term` | `int var`、`double coef` | `{変数ID, 係数}`。有効なIDと有限な係数を指定。各欄に個別の既定値はない |
| `M::Term::operator==(const Term&) const` | 引数は比較相手の項。戻り値 `bool` | 変数IDと係数が両方等しいときに `true`。係数比較に許容差は使わない |
| `M::Fix` | `int var`、`std::int64_t value` | `{整数・二値の変数ID, 固定する整数値}`。各欄に個別の既定値はない |
| `M::Clock` | `std::chrono::steady_clock` の別名 | 締切にはこの時計の `time_point` を使う。`M::Clock::now()` が現在位置 |
| `M::Options` | `std::int64_t time_limit_us = -1` | 1回の呼び出しに与える相対時間。−1は相対時間制限なし、0は探索を進めず現在の結果を読む、正数はマイクロ秒。−1未満は対象外 |
| `M::Options` | `std::optional<M::Clock::time_point> deadline = std::nullopt` | 複数回で共有できる絶対締切。空なら絶対締切を指定しない。相対時間と併用したら早い方が有効 |
| `M::Options` | `bool want_bound = false` | `true` で、確認できた有限の目的境界も依頼する。`false` なら境界の返却を省く |
| `M::Solution` | `std::vector<double> x`、`double objective` | `x` は元の変数数と同じ長さで追加順。整数変数の値も `double` で受け取る。`objective` は共通定数を含む目的値 |
| `M::Result` | `M::Status status` | 呼び出しの終了理由。列挙値は次表の5種類 |
| `M::Result` | `std::optional<M::Solution> feasible` | 現時点で返せる実行可能な候補。空ならその呼び出しで使える解を得ていない。`if (r.feasible)` を確認してから参照する |
| `M::Result` | `std::optional<double> objective_bound` | 最大化なら最適値の上限、最小化なら下限。求められた有限値だけが入る。共通定数と目的の向きは `objective` と同じ。空と0を区別する |

最大化で達成した点が80、境界が95なら、さらに増やせる点数は高々15。最小化で得た費用が80、境界が74なら、さらに削れる費用は高々6。局所求解での境界はその局所問題に対して読む。

### 2.7 終了理由・デバッグ出力・数値の取り扱い

| `M::Status` の値 | 意味 | 呼び出し側での使い方 |
|---|---|---|
| `Optimal` | ライブラリの数値精度で最適と判定 | 解の値を読む。有限な保証境界を別途確認したいときは `want_bound` を指定して `objective_bound` の有無を見る |
| `TimeLimit` | 今回の時間枠の終了時点で、最終結論に至っていない。時間ゼロで途中結果を読んだ場合も含む | `feasible` があれば暫定解として使える。空の場合もある。未編集の全体モデルなら時間を追加して再開できる |
| `Infeasible` | 現在の条件を同時に満たす案が存在しないと判定 | 行や変数の上下限、固定値の組合せを見直す |
| `Unbounded` | 実行可能な出発点があり、目的が改善する方向に際限なく進めると判定 | 有限の最適値はない。返った実行可能点があっても、その目的値を最適値として使わない |
| `NumericalFailure` | 数値計算で可否や最適性を確定できなかった | `feasible` があれば候補として扱い、結果から最適性や実行不能を断定しない |

デバッグ用の三つのストリーム演算子は通常の `os << value` で使用できる。全て引数は出力先と対象値の二つで、省略値はない。返り値は渡した `std::ostream&` なので、続けて改行などを出力できる。

| オーバーロード | 表示内容 |
|---|---|
| `operator<<(std::ostream& os, M::Status status)` | `Optimal` などの列挙子名 |
| `operator<<(std::ostream& os, const M::Solution& s)` | 目的値と変数列。先頭20要素までを表示し、残りがあれば省略件数を付記。解の `x` 自体には全要素が入る |
| `operator<<(std::ostream& os, const M::Result& r)` | 終了理由、境界、解を一行に表示。未取得項目は `none` |

実数の範囲・制約の判定には元の単位で許容差を使う。通常の境界比較では、検査する値を $v$ として $10^{-8}+10^{-10}\lvert v\rvert$。係数・座標の積、同じIDの係数の部分和、行和、目的値が `double` の有限範囲に収まる入力を使う。既定の丸めモードでコンパイルし、`-ffast-math` は使わない。締切は処理の区切りで確認されるソフト締切なので、厳しい制限のある実行では出力などに必要な時間を残す。

## 3. ユースケース

読みたい問題を表から選び、該当するC++コードだけを `main.cpp` にコピーする。二つのヘッダと同じフォルダで次を実行し、掲載した入力例を標準入力に与える。入力を `input.txt` に保存した場合のコマンドは次の通り。

```sh
g++ -std=c++20 -O2 main.cpp -o sample
./sample < input.txt
```

番号が複数出る入力では、特記しない限り問題上の番号は1始まり。整数個数や容量は各問題の説明に従い、標準出力とデバッグ用の標準エラーは区別している。

| 調べたいこと | サンプル |
|---|---|
| 限られた予算で選ぶ | [3.1 費用と時間](#31-予算と作業時間の両方に収まる企画を選ぶ) ／ [3.2 地区の被覆](#32-全地区に届く放送設備を最小費用で選ぶ) ／ [3.3 前提・排他](#33-前提条件と同時実施禁止のある改良計画) ／ [3.13 目標の優先順位](#313-第一目標の成績を保ったまま第二目標を改善する) |
| 量・料金・品質を設計する | [3.4 箱と量り売り](#34-箱買いと量り売りを組み合わせる) ／ [3.5 濃度の範囲](#35-濃度を範囲内に収めて原料を配合する) ／ [3.6 機械の起動費](#36-起動費のかかる機械に生産量を割り当てる) ／ [3.12 段階料金](#312-一定量を超えると割高になる料金で調達する) ／ [3.21 採否と量の積](#321-車載冷蔵庫を使う便だけに割増運賃を付ける) |
| 時間や地点をまたいで計画する | [3.7 シフト](#37-時間帯をまたぐシフトの人数を決める) ／ [3.8 在庫の繰越](#38-今日の仕入れを翌日の在庫に繰り越す) ／ [3.9 二仕事の順序](#39-先に加工する仕事と開始時刻を決める) ／ [3.19 輸送網](#319-固定使用料のある輸送網で流量を決める) |
| 得点・誤差・一致条件を表す | [3.10 最悪時の得点](#310-天気がどちらに転んでも確保できる点数を最大にする) ／ [3.11 希望との差](#311-目標とのずれを最小にして整数個に配る) ／ [3.20 数字の表](#320-行と列で数字が重ならない表を完成させる) |
| 実行中の条件や時間に対応する | [3.14 条件の編集](#314-受注条件が変わった日に計画を更新する) ／ [3.15 初期案と締切](#315-すぐ提出できる修理計画を用意し残り時間で改善する) ／ [3.16 方針の固定](#316-運行方針を固定しその条件下での費用を比較する) ／ [3.17 局所的な再計画](#317-現場で変更を許された設備だけを選び直す) ／ [3.18 終了理由](#318-日別のノルマで実行不能と上限不足を見分ける) |

### 3.1 予算と作業時間の両方に収まる企画を選ぶ

文化祭で企画を選ぶ。各企画は一回だけ実施でき、費用と準備時間の両方が必要になる。一行目は企画数、予算、使える時間。続く各行は費用、準備時間、来場者の見込み数。予算と時間を守って来場者の合計を最大にする。

**入力例**

```text
4 7 6
4 3 8
3 3 7
2 4 6
6 2 12
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int n;
    double budget, hours;
    std::cin >> n >> budget >> hours;

    M p;  // 空のモデルから企画を一つずつ追加する
    std::vector<int> id(n);
    std::vector<M::Term> money, time, visitors;  // 各項には変数IDと、その変数の係数を入れる
    for (int i = 0; i < n; ++i) {
        double cost, work, gain;
        std::cin >> cost >> work >> gain;
        id[i] = p.add_binary();              // 企画iを採用するなら1
        money.push_back({id[i], cost});      // 採用した企画の費用を加算する
        time.push_back({id[i], work});       // 同じ採否を準備時間にも反映する
        visitors.push_back({id[i], gain});   // 採用した企画の来場者を加算する
    }
    p.add_le(money, budget);       // 費用の合計を予算以下にする
    p.add_le(time, hours);         // 準備時間も上限以下にする
    p.maximize(visitors);          // 来場者の合計を最大にする

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    std::cout << r.feasible->objective << '\n';  // 選んだ企画の来場者合計
    bool first = true;
    for (int i = 0; i < n; ++i) {
        if (r.feasible->x[id[i]] == 0) continue;  // 二値変数の解をIDで引く
        if (!first) std::cout << ' ';
        std::cout << i + 1;
        first = false;
    }
    std::cout << '\n';
}
```

**出力例**

```text
15
1 2
```

一行目は来場者数、二行目は選んだ企画の番号（1始まり）。企画1と2の費用はちょうど7、準備時間はちょうど6になる。

### 3.2 全地区に届く放送設備を最小費用で選ぶ

一台で複数の地区に放送が届く。各地区に最低一台は届くように、設備の設置費を最小にしたい。一行目は設備候補数と地区数。各行の先頭は設置費、その後の0または1が各地区に届くかを示す。

**入力例**

```text
3 3
4 1 1 0
3 0 1 1
2 1 0 0
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int n, districts;
    std::cin >> n >> districts;

    M p;  // 候補の採否を決めるモデル
    std::vector<std::vector<int>> reaches(districts);
    std::vector<M::Term> cost;  // 設置した候補だけが費用を持つ
    for (int i = 0; i < n; ++i) {
        double price;
        std::cin >> price;
        const int use = p.add_binary();  // この設備を設置するなら1
        cost.push_back({use, price});    // 設置費を目的に加える
        for (int d = 0; d < districts; ++d) {
            int covers;
            std::cin >> covers;
            if (covers) reaches[d].push_back(use);  // 地区dに届く変数IDを控える
        }
    }
    for (const auto& ids : reaches) {
        p.add_sum(ids, 1, M::inf);  // この地区に届く設備を少なくとも一台選ぶ
    }
    p.minimize(cost);  // 設置費の合計を最小にする

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    std::cout << r.feasible->objective << '\n';  // 必要な最小費用
}
```

**出力例**

```text
5
```

候補2で地区2・3を、候補3で地区1をカバーする。出力は最小設置費。届く候補のない地区があれば `Infeasible` が出る。

### 3.3 前提条件と同時実施禁止のある改良計画

改良を一つ選ぶと効用が得られるが、先に必要な改良や、同時には選べない組がある。一行目は候補数、選べる最大数、前提条件数、禁止ペア数。次の行は各候補の効用。その後の前提ペア `a b` は「aを選ぶならbも必要」、禁止ペアは「両方は選べない」。入力番号は1始まり。

**入力例**

```text
4 2 1 1
2 8 7 6
2 1
3 4
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int n, limit, pre, conflict;
    std::cin >> n >> limit >> pre >> conflict;

    M p;  // 各改善を採用するか決める
    std::vector<int> id(n);
    std::vector<double> value(n);
    for (int i = 0; i < n; ++i) {
        std::cin >> value[i];
        id[i] = p.add_binary();  // 候補iを選べば1。追加順がvalueと一致する
    }
    p.add_sum(id, 0, limit);  // 全候補から選べる個数の上限
    for (int t = 0; t < pre; ++t) {
        int a, b;
        std::cin >> a >> b;
        p.add_le({{id[a-1], 1}, {id[b-1], -1}}, 0);  // aの採否 <= bの採否
    }
    for (int t = 0; t < conflict; ++t) {
        int a, b;
        std::cin >> a >> b;
        p.add_sum({id[a-1], id[b-1]}, 0, 1);  // この二つは高々一つまで
    }
    p.maximize(value);  // ID順に並んだ効用を係数として一括設定する

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    std::cout << r.feasible->objective << '\n';  // 条件を守れる最大効用
}
```

**出力例**

```text
10
```

効用8の候補2と、その前提である候補1を選んで合計10。前提関係の向きを逆にすると別問題になる。

### 3.4 箱買いと量り売りを組み合わせる

材料を注文量ぴったり購入する。箱は割れず、量り売りは端数を買える。一行に必要kg数、購入可能な箱数、1箱のkg数、箱の価格、量り売りの上限kg数、量り売りのkg単価を与える。

**入力例**

```text
10.5 3 4 5 10.5 3
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int stock;
    double need, size, price, loose_max, unit;
    std::cin >> need >> stock >> size >> price >> loose_max >> unit;

    M p;  // 決定は整数の箱数と連続のkg数
    const int boxes = p.add_integer(0, stock);  // 0箱から在庫まで、整数だけを許す
    const int loose = p.add_var(0, loose_max);  // 量り売りには小数を許す
    p.add_eq({{boxes, size}, {loose, 1}}, need);  // 箱に入る量と量り売りの合計を注文量に合わせる
    p.minimize({{boxes, price}, {loose, unit}});  // 箱代と量り売り代の合計

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    const auto& s = *r.feasible;  // ID順の個数・重量と目的値を読む
    // 箱数、ばらのkg、費用
    std::cout << s.x[boxes] << ' ' << s.x[loose] << ' ' << s.objective << '\n';
}
```

**出力例**

```text
2 2.5 17.5
```

4kg箱を2箱、量り売りで2.5kg買う。最後の17.5は合計費用。箱の係数には、重さを計算するときは4、費用を計算するときは5を使う。

### 3.5 濃度を範囲内に収めて原料を配合する

二種類の液体を指定量だけ混ぜる。安い方だけでは成分濃度が不足する。一行目は総量kg、必要な最低濃度と最高濃度（%）。続く二行は各原料の濃度（%）とkg単価。混合後に体積や重量が失われないものとする。

**入力例**

```text
10 30 45
20 2
60 5
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    double total, low, high;
    std::array<double, 2> percent, price;
    std::cin >> total >> low >> high;
    for (int i = 0; i < 2; ++i) std::cin >> percent[i] >> price[i];

    M p(2);  // ID 0と1に、非負の連続変数を原料ごとに作る
    p.add_eq(std::array{1., 1.}, total);  // 二つの重量の合計を固定する
    p.add_row(percent, total * low, total * high);  // 両辺で同じ百分率の単位を使う
    p.minimize(price);  // ID順のkg単価を渡し、合計費用を最小化する

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    const auto& s = *r.feasible;  // 二つの重量と費用を取り出す
    std::cout << s.x[0] << ' ' << s.x[1] << ' ' << s.objective << '\n';  // 第1原料、第2原料、費用
}
```

**出力例**

```text
7.5 2.5 27.5
```

原料を7.5kgと2.5kg使うと、濃度はちょうど30%、費用は27.5。総量を先に固定してあるので、比率の条件も足し算で書ける。

### 3.6 起動費のかかる機械に生産量を割り当てる

機械を起動すると一律の料金がかかり、その後は生産量に応じて費用が増える。一行目は機械数と必要な生産量。続く行は各機械の容量、起動費、単位あたりの生産費。必要量をぴったり生産する。

**入力例**

```text
2 7.5
6 4 1
10 1 3
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int n;
    double demand;
    std::cin >> n >> demand;

    M p;  // 起動と生産量を同時に決める
    std::vector<int> amount(n);
    std::vector<M::Term> cost;  // 起動費と従量費を同じ目的に集める
    for (int i = 0; i < n; ++i) {
        double cap, fee, unit;
        std::cin >> cap >> fee >> unit;
        const int on = p.add_binary();             // この機械を起動すれば1
        amount[i] = p.add_var(0, cap);             // 生産量は非負で端数も可
        p.add_le({{amount[i], 1}, {on, -cap}}, 0);  // 生産量 <= 容量×起動。停止時は0
        cost.push_back({on, fee});                 // 起動したときだけ固定費
        cost.push_back({amount[i], unit});         // 作った量に比例する費用
    }
    p.add_sum(amount, demand, demand);  // 全機械の合計が需要に一致する
    p.minimize(cost);  // 固定費と従量費を合わせて最小にする

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    std::cout << r.feasible->objective << '\n';  // 総費用
    for (int i = 0; i < n; ++i) {
        if (i) std::cout << ' ';
        std::cout << r.feasible->x[amount[i]];  // i番目の機械で生産する量
    }
    std::cout << '\n';
}
```

**出力例**

```text
15.5
6 1.5
```

単価の安い機械を容量いっぱいの6まで使い、残り1.5をもう一台で作る。起動費を含む合計が15.5で、二行目は入力順の生産量。

### 3.7 時間帯をまたぐシフトの人数を決める

午前・昼・夕の必要人数を満たす。「午前と昼」「昼と夕」「夕だけ」の三種類のシフトがあり、各シフトに割り当てる人数は整数。入力の一行目は三つの必要人数、二行目は三種類のシフトの一人分の人件費（全て正）。

**入力例**

```text
2 4 3
5 6 2
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int morning, noon, evening;
    std::array<double, 3> wage;
    std::cin >> morning >> noon >> evening >> wage[0] >> wage[1] >> wage[2];

    M p;  // 変数は人を何人ずつ割り当てるか
    const int a = p.add_integer();  // 午前と昼。既定の下限は0で上限はない
    const int b = p.add_integer();  // 昼と夕
    const int c = p.add_integer();  // 夕だけ
    p.add_ge({{a, 1}}, morning);          // 午前に働くのはaだけ
    p.add_sum({a, b}, noon, M::inf);      // 昼はaとbの人数を合わせられる
    p.add_sum({b, c}, evening, M::inf);   // 夕はbとcで必要人数を満たす
    p.minimize(wage);                     // 追加した順に各シフトの賃金を掛ける

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    const auto& s = *r.feasible;  // 最適なシフトごとの人数と費用
    // 三つの人数、総人件費
    std::cout << s.x[a] << ' ' << s.x[b] << ' ' << s.x[c] << ' ' << s.objective << '\n';
}
```

**出力例**

```text
2 2 1 24
```

午前と昼に2人、昼と夕に2人、夕だけに1人。各時間帯で2人、4人、3人となり、合計人件費は24。

### 3.8 今日の仕入れを翌日の在庫に繰り越す

店が数日間の需要と仕入れ単価を見て、何個ずつ買うかを決める。開店時と最終日の閉店時の在庫は0。一行目は日数、保管できる個数、一個を一晩置く保管費。各日の行はその日の需要、仕入れ上限、単価。仕入れた商品はその日から使える。

**入力例**

```text
3 3 1
2 4 1
4 4 5
2 4 3
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int days, storage;
    double holding;
    std::cin >> days >> storage >> holding;

    M p;  // 同じモデルに全日分の変数を作る
    std::vector<int> buy(days), left(days);
    std::vector<M::Term> cost;  // 仕入れ費と閉店後の保管費を足す
    for (int t = 0; t < days; ++t) {
        int need, limit;
        double unit;
        std::cin >> need >> limit >> unit;
        buy[t] = p.add_integer(0, limit);  // 当日の仕入れ数
        left[t] = p.add_integer(0, t + 1 == days ? 0 : storage);  // 最終日の残りは0
        std::vector<M::Term> balance{{buy[t], 1}, {left[t], -1}};  // 仕入れから閉店時の残りを引く
        if (t > 0) balance.push_back({left[t-1], 1});  // 前日の残りを今日の供給に加える
        p.add_eq(balance, need);           // 前日在庫＋仕入れ−本日在庫＝本日需要
        cost.push_back({buy[t], unit});    // 仕入れ個数にその日の単価を掛ける
        cost.push_back({left[t], holding});  // 一晩繰り越す在庫の費用
    }
    p.minimize(cost);  // 期間全体の費用を最小にする

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    std::cout << r.feasible->objective << '\n';  // 最小費用
    for (int t = 0; t < days; ++t) {
        if (t) std::cout << ' ';
        std::cout << r.feasible->x[buy[t]];  // その日の発注個数
    }
    std::cout << '\n';
}
```

**出力例**

```text
22
4 2 2
```

初日に4個買い、売れ残った2個を翌日に使う。仕入れ費20に一晩の保管費2を加えた22が最小。二行目は毎日の仕入れ個数。

### 3.9 先に加工する仕事と開始時刻を決める

一台の装置で二つの仕事を途中で止めずに処理する。二つは重ねられない。入力は作業終了期限Hと、各仕事の「開始可能時刻、所要時間、完了時刻の重み」。重みの大きい仕事ほど早く終わる価値がある。時刻は0以上、各仕事は単独ならHまでに終了可能とする。

**入力例**

```text
12
0 4 1
1 2 4
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    double H, ra, da, wa, rb, db, wb;
    std::cin >> H >> ra >> da >> wa >> rb >> db >> wb;

    M p;  // 二択の順番と、連続した開始時刻を一緒に決める
    const int a = p.add_var(ra, H - da);  // Aの開始可能な範囲
    const int b = p.add_var(rb, H - db);  // Bも期限までに完了させる
    const int first = p.add_binary();     // 1ならAが先、0ならBが先
    p.add_le({{a, 1}, {b, -1}, {first, H}}, H - da);  // 1なら A開始＋所要時間 <= B開始
    p.add_le({{b, 1}, {a, -1}, {first, -H}}, -db);    // 0なら B開始＋所要時間 <= A開始
    p.minimize({{a, wa}, {b, wb}}, wa * da + wb * db);  // 開始に加えて所要時間分も目的に含める

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    const auto& s = *r.feasible;  // 開始時刻と重み付き完了時刻の合計
    std::cout << s.x[a] << ' ' << s.x[b] << ' ' << s.objective << '\n';  // A開始、B開始、目的値
}
```

**出力例**

```text
3 1 19
```

Bの到着を時刻1まで待ち、Bを1〜3、Aを3〜7に処理する。出力はAの開始、Bの開始、重み付き完了時刻の合計。最後の値は `1×7 + 4×3 = 19`。

### 3.10 天気がどちらに転んでも確保できる点数を最大にする

イベントに二種類の道具セットを計K箱持参する。各セットは晴れと雨で点数が異なる。天気を見てから箱を入れ替えることはできない。一行目はK、続く二行は各セット一箱の晴天時・雨天時の点数。二つの天気のうち低い方の点数を、できるだけ高くする。

**入力例**

```text
3
4 1
1 5
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int count;
    double sun_a, rain_a, sun_b, rain_b;
    std::cin >> count >> sun_a >> rain_a >> sun_b >> rain_b;

    M p;  // 天気が決まる前の共通の計画を一つだけ持つ
    const int a = p.add_integer(0, count);   // Aの持参箱数
    const int b = p.add_integer(0, count);   // Bの持参箱数
    const int z = p.add_var(-M::inf, M::inf);  // どちらの天気でも得られる点数。負点にも対応
    p.add_sum({a, b}, count, count);         // 合計ちょうどK箱
    p.add_le({{z, 1}, {a, -sun_a}, {b, -sun_b}}, 0);    // zは晴天の点数以下
    p.add_le({{z, 1}, {a, -rain_a}, {b, -rain_b}}, 0);  // zは雨天の点数以下
    p.maximize({{z, 1}});  // 小さい方のシナリオ得点までzを引き上げる

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    const auto& s = *r.feasible;  // 共通の計画と、その保証点数
    std::cout << s.x[a] << ' ' << s.x[b] << ' ' << s.objective << '\n';  // A箱数、B箱数、低い方の点
}
```

**出力例**

```text
2 1 7
```

Aを2箱、Bを1箱にすると、晴れは9点、雨は7点。どちらの日にも約束できる点数は7。二つのシナリオが同じ箱数を共有する点が重要である。

### 3.11 目標とのずれを最小にして整数個に配る

チーム別の希望数は小数でも、配れる備品は整数個。総数を全て配り、各チームの「実際の配分と希望数の差の絶対値」の合計を最小にする。一行目はチーム数と総数、次の行はチーム順の希望数。

**入力例**

```text
3 7
2.75 3 1.25
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int n, total;
    std::cin >> n >> total;

    M p;  // 整数の配分と、連続量のずれを組み合わせる
    std::vector<int> give(n);
    std::vector<M::Term> penalty;  // 各チームのずれを一回ずつ足す
    for (int i = 0; i < n; ++i) {
        double target;
        std::cin >> target;
        give[i] = p.add_integer(0, total);   // チームiの備品数
        const int dev = p.add_var();         // 差の大きさ。既定で0以上
        p.add_le({{give[i], 1}, {dev, -1}}, target);    // dev >= 配分−希望
        p.add_ge({{give[i], 1}, {dev, 1}}, target);     // dev >= 希望−配分
        penalty.push_back({dev, 1});         // devを目的で小さくすると絶対値になる
    }
    p.add_sum(give, total, total);  // 全ての備品をちょうど一度配る
    p.minimize(penalty);            // 個々のずれの合計を最小化

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    std::cout << r.feasible->objective << '\n';  // 絶対誤差の合計
    for (int i = 0; i < n; ++i) {
        if (i) std::cout << ' ';
        std::cout << r.feasible->x[give[i]];  // 入力順の整数配分
    }
    std::cout << '\n';
}
```

**出力例**

```text
0.5
3 3 1
```

配分3、3、1は合計7。希望との差は0.25、0、0.25なので出力の合計は0.5。多すぎても少なすぎても同じように数えられる。

### 3.12 一定量を超えると割高になる料金で調達する

電力を固定量の電池パックと外部供給で賄う。外部供給の最初の一定量は安く、超過分だけ高くなる。一行目は必要量、1パックの供給量、購入上限個数、1パックの価格。二行目は安い区分の上限、安い単価、高い単価。両単価は非負で、後者の方が高い。

**入力例**

```text
10 4 2 11
3 2 7
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int stock;
    double need, size, pack_cost, threshold, low_cost, high_cost;
    std::cin >> need >> size >> stock >> pack_cost >> threshold >> low_cost >> high_cost;

    M p;  // 固定量パックと、料金帯別の購入量を決める
    const int packs = p.add_integer(0, stock);   // 購入するパックの整数個数
    const int cheap = p.add_var(0, threshold);   // 割安な料金が適用される量
    const int extra = p.add_var(0, need);        // 超過料金が適用される量
    p.add_eq({{packs, size}, {cheap, 1}, {extra, 1}}, need);  // 過不足なく調達する
    // 高い区分は余った需要分だけ使う
    p.minimize({{packs, pack_cost}, {cheap, low_cost}, {extra, high_cost}});

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    const auto& s = *r.feasible;  // 料金帯ごとの使用量も解に含まれる
    // パック数、割安量、超過量、費用
    std::cout << s.x[packs] << ' ' << s.x[cheap] << ' ' << s.x[extra] << ' ' << s.objective << '\n';
}
```

**出力例**

```text
2 2 0 26
```

2パックで8単位を用意し、残り2単位を安い区分で購入する。安い区分で買えるうちは高い区分を使う理由がないので、この順序を表すための追加の二値変数は要らない。

### 3.13 第一目標の成績を保ったまま第二目標を改善する

避難所を最大Kか所開ける。まず収容人数を最大にし、その人数を保てる配置の中から運営費が最小のものを選ぶ。一行目は候補数とK、以降は各候補の収容人数（非負整数）と運営費。入力例程度の整数合計を扱う。

**入力例**

```text
3 1
9 20
9 12
8 2
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int n, limit;
    std::cin >> n >> limit;

    M p;  // 同じモデルを第一段階と第二段階で使う
    std::vector<int> open(n), seats(n);
    std::vector<double> fee(n);
    for (int i = 0; i < n; ++i) {
        std::cin >> seats[i] >> fee[i];
        open[i] = p.add_binary();  // 候補iを開くなら1。係数配列と同じ順に追加
    }
    p.add_sum(open, 0, limit);     // 開ける場所の数の上限
    p.maximize(seats);             // 第一目標は収容人数
    const auto first = p.solve();  // 第一目標の最適値を得る
    if (first.status != M::Status::Optimal || !first.feasible) {  // 時間切れの暫定値を固定しない
        std::cout << first.status << '\n';  // 第一段階を確定できない場合
        return 0;
    }
    int best = 0;
    for (int i = 0; i < n; ++i) {
        if (first.feasible->x[open[i]] == 1) best += seats[i];  // 選択結果から整数人数を数え直す
    }
    p.add_eq(seats, best);  // 最良の収容人数を保つ案だけを残す
    p.minimize(fee);        // 目的全体を運営費に切り替える

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    std::cout << best << ' ' << r.feasible->objective << '\n';  // 第一目標の人数、第二目標の費用
}
```

**出力例**

```text
9 12
```

最大の収容人数は9人。人数が同じ二つの候補のうち運営費12の方を選ぶ。二つの目標は優先順が明確なので、それぞれを一回ずつ解ける。

### 3.14 受注条件が変わった日に計画を更新する

印刷所はA・Bをそれぞれ最大3組作り、初日は1組に用紙を2枚・3枚使い、利益は5・8。入力一行目は初日の用紙上限。二行目は翌日の使用枚数の下限・上限、B一組の新しい用紙枚数、Bの在庫、新しいAの利益、一律の手数料。同じ印刷所について二日分を別々に解く。

**入力例**

```text
6
3 8 4 1 6 2
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int initial, low, high, stock_b;
    double paper_b, gain_a, fee;
    std::cin >> initial >> low >> high >> paper_b >> stock_b >> gain_a >> fee;

    M p;  // モデルを翌日にも利用する
    const int a = p.add_integer(0, 3);  // Aの組数
    const int b = p.add_integer(0, 3);  // Bの組数
    const int paper = p.add_le({{a, 2}, {b, 3}}, initial);  // 返った行IDを控えておく
    p.maximize({{a, 5}, {b, 8}});  // 初日の目的を設定
    const auto first = p.solve();  // 初日分を求解する
    if (first.status != M::Status::Optimal || !first.feasible) {  // 初日分の結果を確認
        std::cout << first.status << '\n';  // 終了理由を表示
        return 0;
    }
    std::cout << first.feasible->objective << '\n';  // 条件を変える前の最大利益

    p.set_row_bounds(paper, low, high);                 // 片側だった用紙制約に下限も付ける
    p.set_row_terms(paper, {{a, 2}, {b, paper_b}});     // 行の全係数を置換。Aの係数も渡す
    p.set_var_bounds(b, 0, stock_b);                    // Bの新しい在庫に合わせる
    p.set_objective_coefficient(a, gain_a);              // Aの単位利益だけを置換
    p.set_objective_offset(-fee);                        // 一律手数料を目的値から一度引く

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    const auto& s = *r.feasible;  // 翌日の条件を満たす解
    std::cout << s.objective << ' ' << s.x[a] << ' ' << s.x[b] << '\n';  // 手数料控除後の利益と組数
}
```

**出力例**

```text
16
18 2 1
```

初日はBを2組作る。翌日はAを2組、Bを1組作り、利益20から手数料2を引いて18。行IDは制約の編集、変数IDは在庫や利益の編集に使う。

### 3.15 すぐ提出できる修理計画を用意し、残り時間で改善する

工数上限内で修理する箇所を選び、回復点数を最大にする。まず入力順に入るものを採用し、提出可能な案を登録する。一行目は箇所数、工数上限、改善に使う総マイクロ秒数（0以上の小さな値）。各行は修理の正の工数と正の点数。入力例では、時間ゼロでも案が返ることを確かめる。

**入力例**

```text
3 5 0
2 3
3 4
5 10
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int n, cap;
    std::int64_t budget_us;
    std::cin >> n >> cap >> budget_us;

    M p;  // 修理するかを決めるモデル
    std::vector<double> labor(n), reward(n), start(n);
    int remaining = cap;
    for (int i = 0; i < n; ++i) {
        int work;
        std::cin >> work >> reward[i];
        const int id = p.add_binary();  // 追加順のIDはi。初期案も同じ順に作る
        labor[id] = work;
        if (work <= remaining) {
            start[id] = 1;
            remaining -= work;
        }
    }
    p.add_le(labor, cap);  // 総工数を上限以下にする
    p.maximize(reward);    // 修理による回復点を最大化する
    if (!p.offer_solution(start)) return 1;  // 実行可能な完成案を先に確保する

    std::mt19937 rng(42);
    M::Options opt;  // 一回の時間枠と、全呼び出し共通の締切を指定する
    opt.time_limit_us = 1000;  // 一回の探索に約1msずつ渡す
    opt.deadline = M::Clock::now() + std::chrono::microseconds(budget_us);  // 求解全体の終了時刻
    opt.want_bound = true;  // 取得できれば最大点の上限も読む
    auto r = p.solve({.time_limit_us = 0, .want_bound = true});  // 探索開始前の登録案を取り出す
    while (r.status == M::Status::TimeLimit && M::Clock::now() < *opt.deadline) {  // 時間が残れば再開
        r = p.solve(opt, rng);  // 同じpで探索を続ける。求解側はrngを消費しない
    }
    std::cout << r.status << '\n';  // 時間切れでも解がある場合がある
    if (r.feasible) std::cout << r.feasible->objective << '\n';  // 提出可能な案の点数
    if (r.objective_bound) std::cout << *r.objective_bound << '\n';  // 値0も有効な上限
    else std::cout << "none\n";
}
```

**出力例**

```text
TimeLimit
7
none
```

一行目は終了理由、二行目は返った修理案の点数、三行目は最大点の確認済み上限（未取得なら `none`）。総時間を例えば50000に変えると、同じモデルを短い時間枠で繰り返し改善する。この入力の最適値は、三番目だけを修理した10。時間を与えた実行の終了理由や境界の有無は、その時点までの進み具合で決まる。

### 3.16 運行方針を固定し、その条件下での費用を比較する

1kg箱を運ぶ自社便と、kg単位で頼める外注便がある。「自社便は休止」「自社便を出して指定の箱数を運ぶ」「全て自由」を比較したい。一行に受注kg、箱数上限、配車料、自社の箱単価、外注kg単価、比較する固定箱数の順で与える。

**入力例**

```text
2.5 4 2 1 4 1
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int max_boxes, fixed_boxes;
    double need, fee, box_cost, unit;
    std::cin >> need >> max_boxes >> fee >> box_cost >> unit >> fixed_boxes;

    M p;  // 元の配送条件を保持する
    const int on = p.add_binary();                    // 自社便を出すなら1
    const int boxes = p.add_integer(0, max_boxes);    // 自社の箱数
    const int hire = p.add_var(0, need);              // 外注するkg数
    p.add_le({{boxes, 1}, {on, -double(max_boxes)}}, 0);  // 自社便を休むと箱数も0
    p.add_eq({{boxes, 1}, {hire, 1}}, need);         // 合計を受注kgに一致させる
    p.minimize({{on, fee}, {boxes, box_cost}, {hire, unit}});  // 配車、自社、外注の費用
    std::mt19937 rng(7);
    // 固定は整数変数だけ。境界もこの局所域のもの
    const auto off = p.solve_fixed({{on, 0}}, {.want_bound = true}, rng);
    const std::array<M::Fix, 2> fixed{{{on, 1}, {boxes, fixed_boxes}}};   // 各組は変数IDと固定値
    const auto specific = p.solve_fixed(fixed);  // 全整数を固定しても連続の外注量は自由
    const auto global = p.solve();               // 元モデルの固定範囲は変わっていない
    for (const auto* r : {&off, &specific, &global}) {  // 三つの結果を順に読む
        if (r->status == M::Status::Optimal && r->feasible) {  // 個別の条件で解を確認
            std::cout << r->feasible->objective << '\n';  // その条件下での最小費用
        } else {
            std::cout << r->status << '\n';  // 固定条件が両立しない場合など
        }
    }
}
```

**出力例**

```text
10
9
6
```

自社休止なら全量外注で10。自社1箱なら配車料2・箱代1・外注1.5kgで計9。全体の最適案は自社2箱と外注0.5kgで6。最初の二行はそれぞれ固定を課した場合の答えである。

### 3.17 現場で変更を許された設備だけを選び直す

稼働中の設備計画を修正する。各設備は稼働すれば一定の供給量と費用を持ち、不足分は外部から購入できる。入力一行目は設備数、必要量、外部単価。続く各行は供給量・稼働費・現在の採否。最後に、変更可能な候補数、今回自由にする数、乱数シードと、候補の設備番号（1始まり、重複なし）を与える。全費用は正で、余分な供給は許す。

**入力例**

```text
3 7 7
3 4 1
4 6 0
5 9 0
1 1 42
2
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int n;
    double need, unit;
    std::cin >> n >> need >> unit;

    M p;  // 設備の採否を部分的に見直すモデル
    std::vector<int> id(n);
    std::vector<double> center(n + 1);
    std::vector<M::Term> supply, cost;  // 供給量と費用の係数
    double available = 0;
    for (int i = 0; i < n; ++i) {
        double capacity, fee;
        int on;
        std::cin >> capacity >> fee >> on;
        id[i] = p.add_binary();                // 設備iを使うなら1
        center[id[i]] = on;                   // 中心案は変数IDの順に格納する
        supply.push_back({id[i], capacity});  // 稼働すると供給が増える
        cost.push_back({id[i], fee});         // 稼働時の費用
        available += capacity * on;
    }
    const int external = p.add_var(0, need);    // 外部調達は連続量
    center[external] = std::max(0., need - available);  // 中心案も必要量を満たすようにする
    supply.push_back({external, 1});          // 外部調達1単位も供給1単位
    cost.push_back({external, unit});         // 外部調達の単価
    p.add_ge(supply, need);                   // 必要量以上を供給
    p.minimize(cost);                         // 稼働費＋外部調達費
    if (!p.offer_solution(center)) return 1;  // 0/1や需給条件も含めて出発案を検算

    int candidates, count;
    unsigned seed;
    std::cin >> candidates >> count >> seed;
    std::vector<int> free_ids(candidates);
    for (int& j : free_ids) {
        int number;
        std::cin >> number;
        j = id[number - 1];  // 現場の番号をモデルの整数変数IDに対応させる
    }
    std::mt19937 rng(seed);
    std::shuffle(free_ids.begin(), free_ids.end(), rng);  // 乱数を使うのは外側の候補選択
    free_ids.resize(count);  // 入力は0以上、候補数以下
    const auto base = p.solve_near(center, {});  // 全設備を中心に固定し、外部調達だけを最適化
    // 指定設備と全連続変数が自由。求解側はrngを消費しない
    const auto r = p.solve_near(center, free_ids, {}, rng);
    for (const auto* plan : {&base, &r}) {  // 出発案と局所解の費用を比較
        if (plan->status == M::Status::Optimal && plan->feasible) {  // 各範囲で最適か確認する
            std::cout << plan->feasible->objective << '\n';  // その範囲での最小費用
        } else {
            std::cout << plan->status << '\n';  // 解を確定できないときの理由
        }
    }
}
```

**出力例**

```text
32
10
```

出発案は設備1で3単位、外部で4単位を調達し、費用32。設備2の変更を許すと、設備1と2で7単位を賄えて費用10。自由にする設備を減らした場合は、入力シードで選んだ範囲だけを調べる。

### 3.18 日別のノルマで、実行不能と上限不足を見分ける

一日の制作数を最大にする。ノルマが設備の上限を超える日もある。さらに、上限を付け忘れたデータの挙動も調べたい。一行目は日数とデバッグ指定（0は通常、1は結果全体、2は解だけを標準エラーに表示）。各行は非負整数の最低個数と設備上限。上限−1を「上限なし」の入力記号にする。

**入力例**

```text
3 0
2 5
6 5
2 -1
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int days, debug;
    std::cin >> days >> debug;

    M p;  // 同じ生産モデルに日ごとの条件を入れる
    const int qty = p.add_integer();                   // 0以上の制作数
    const int quota = p.add_ge({{qty, 1}}, 0);          // 最低個数を表す行のID
    p.maximize({{qty, 1}});                             // できるだけ多く作る
    for (int t = 0; t < days; ++t) {
        int lower, upper;
        std::cin >> lower >> upper;
        p.set_rhs(quota, lower);                       // 片側制約の右辺を当日のノルマに更新する
        p.set_var_bounds(qty, 0, upper < 0 ? M::inf : double(upper));  // 上限なしは正の無限大で表す
        const auto r = p.solve();                      // 今日の条件で解き直す
        if (debug == 1) std::cerr << r << '\n';         // 結果を一行で確認。配列表示は先頭20要素まで
        if (debug == 2 && r.feasible) std::cerr << *r.feasible << '\n';  // 実行可能解だけを表示
        std::cout << r.status;                         // どの終了理由でも明示する
        // 有限の最適値が得られたときだけ数値を出す
        if (r.status == M::Status::Optimal && r.feasible) {
            std::cout << ' ' << r.feasible->objective;       // その日の最大個数
        }
        std::cout << '\n';
    }
}
```

**出力例**

```text
Optimal 5
Infeasible
Unbounded
```

最初の日は5個。次の日は最低6個と最大5個が両立しない。最後の日は作れる案があり、いくらでも個数を増やせるため、有限の最大値がない。

### 3.19 固定使用料のある輸送網で流量を決める

供給地点から需要地点まで荷物を送る。道路ごとに運べる量の上限、使うと一度だけかかる固定費、単位流量あたりの費用がある。一行目は地点数、道路数、供給元・需要先の番号（異なる、1始まり）、送る量。各道路は始点、終点、容量、固定費、単価。道路は有向、費用は非負で、荷物は分けて送れる。

**入力例**

```text
3 3 1 3 5
1 2 4 1 1
2 3 4 2 1
1 3 5 0 4
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int n, m, source, sink;
    double demand;
    std::cin >> n >> m >> source >> sink >> demand;

    M p;  // 道路を使うかと、その道路を通す量を決める
    std::vector<int> flow(m);
    std::vector<std::vector<M::Term>> balance(n);  // 地点ごとの流出−流入
    std::vector<M::Term> cost;                     // 道路の固定費と従量費
    for (int e = 0; e < m; ++e) {
        int u, v;
        double cap, fee, unit;
        std::cin >> u >> v >> cap >> fee >> unit;
        const int on = p.add_binary();                      // 道路を使える状態にするなら1
        flow[e] = p.add_var(0, cap);                        // この道路の連続流量
        p.add_le({{flow[e], 1}, {on, -cap}}, 0);            // 道路を閉じた場合の流量は0
        balance[u-1].push_back({flow[e], 1});              // 始点からの流出
        balance[v-1].push_back({flow[e], -1});             // 終点への流入
        cost.push_back({on, fee});                         // 開いた道路に一回分の料金
        cost.push_back({flow[e], unit});                   // 通した量に応じる料金
    }
    for (int i = 0; i < n; ++i) {
        double net = 0;
        if (i + 1 == source) net = demand;
        if (i + 1 == sink) net = -demand;
        p.add_eq(balance[i], net);  // 中継地点では流出＝流入。始点・終点だけ差を許す
    }
    p.minimize(cost);  // 網全体の費用を最小化する

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    std::cout << r.feasible->objective << '\n';  // 固定費を含む最小費用
    for (int e = 0; e < m; ++e) {
        if (e) std::cout << ' ';
        std::cout << r.feasible->x[flow[e]];  // 道路の入力順に流量を読む
    }
    std::cout << '\n';
}
```

**出力例**

```text
15
4 4 1
```

中継地点2に4単位入れば、そこから4単位出なければならない。安い中継経路に4単位、直行に残り1単位を載せると、従量費12と固定費3で合計15。二行目は道路を入力した順の流量。

### 3.20 行と列で数字が重ならない表を完成させる

一辺Nの表の各マスに1〜Nの数字を一つずつ置き、どの行・列にも全ての数字が一度ずつ出るようにする。先に埋まった数字は動かせない。入力はNとN行の盤面。0が空欄で、ほかの値は1〜N。目的は条件を満たす表を一枚得ること。複数解ならその一つを出力する。

**入力例**

```text
3
1 0 3
0 3 1
3 1 0
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    int n;
    std::cin >> n;

    M p;  // 目的を設定しなければ、条件を全て満たす表を探す
    std::vector<std::vector<int>> cell(n*n), row(n*n), col(n*n);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            int clue;
            std::cin >> clue;
            for (int d = 0; d < n; ++d) {
                const int take = p.add_binary();           // マス(i,j)の数字がd+1なら1
                cell[i*n+j].push_back(take);               // このマスが選べる数字
                row[i*n+d].push_back(take);                // この行で数字d+1を置ける場所
                col[j*n+d].push_back(take);                // この列で数字d+1を置ける場所
                if (clue == d + 1) p.set_var_bounds(take, 1, 1);  // 問題文で指定済みの数字を固定
            }
        }
    }
    for (int k = 0; k < n*n; ++k) {
        p.add_sum(cell[k], 1, 1);  // 各マスにちょうど一つ
        p.add_sum(row[k], 1, 1);   // 各行に各数字がちょうど一つ
        p.add_sum(col[k], 1, 1);   // 各列に各数字がちょうど一つ
    }

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (j) std::cout << ' ';
            for (int d = 0; d < n; ++d) {
                if (r.feasible->x[cell[i*n+j][d]] == 1) std::cout << d + 1;  // 選んだ数字を表示
            }
        }
        std::cout << '\n';
    }
}
```

**出力例**

```text
1 2 3
2 3 1
3 1 2
```

一つの二値変数を「このマスにこの数字を置く」と読む。その変数がマス、行、列の三つの条件に参加する。価値に差をつける必要がないので目的は初期値の0のままでよい。

### 3.21 車載冷蔵庫を使う便だけに割増運賃を付ける

同じ便の全荷物は常温か冷蔵のどちらかで運ぶ。冷蔵庫を積むと容量が減って固定費が掛かるが、冷蔵したkgに割増運賃が付く。入力は通常容量、冷蔵時容量、基本kg単価、割増kg単価、冷蔵の固定費。容量は `0 ≤ 冷蔵時容量 ≤ 通常容量`。運べる荷物は十分にある。

**入力例**

```text
5 3 2 3 2
```

**コード**

```cpp
#include "mixed_integer_linear_program_v08.hpp"  // MILP本体。依存するLPヘッダも同じ場所に置く

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;  // モデルと関連型の短い名前

int main() {
    double cap, chilled, base, bonus, fee;
    std::cin >> cap >> chilled >> base >> bonus >> fee;

    M p;  // 冷蔵の二択と自由に選べる輸送量を組み合わせる
    const int on = p.add_binary();            // 冷蔵する便なら1
    const int x = p.add_var(0, cap);          // 便全体で運ぶkg
    const int y = p.add_var(0, cap);          // 割増の対象になるkg
    p.add_le({{x, 1}, {on, cap - chilled}}, cap);  // 冷蔵したときだけ容量をchilledに下げる
    p.add_le({{y, 1}, {x, -1}}, 0);               // 割増対象は全輸送量以下
    p.add_le({{y, 1}, {on, -cap}}, 0);            // 冷蔵しないとyは0
    p.add_ge({{y, 1}, {x, -1}, {on, -cap}}, -cap);  // 冷蔵時はy >= xとなり、y=xが成立
    p.maximize({{x, base}, {y, bonus}, {on, -fee}});  // 基本運賃＋割増−固定費

    const auto r = p.solve();  // 時間制限なしで元の問題を解く
    if (r.status != M::Status::Optimal || !r.feasible) {  // 最適と確認できた解だけを以下で使う
        std::cout << r.status << '\n';  // 解を使えない場合は、その終了理由を表示する
        return 0;
    }
    const auto& s = *r.feasible;  // 採否、二つの数量、利益を取得
    // 冷蔵、輸送kg、割増kg、利益
    std::cout << s.x[on] << ' ' << s.x[x] << ' ' << s.x[y] << ' ' << s.objective << '\n';
}
```

**出力例**

```text
1 3 3 13
```

冷蔵で3kg運ぶと基本運賃6、割増9、固定費2で利益13。常温で5kgなら10。出力は冷蔵の採否、全輸送kg、割増対象kg、利益。採否と輸送量の掛け算は、上限を使った三つの不等式で表せる。
