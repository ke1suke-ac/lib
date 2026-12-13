# 連続線形計画 LinearProgram　用途別C++サンプルコード集

対象は [linear_program_v14.hpp](linear_program_v14.hpp)。たとえば「利益を最大にしたい」なら例01、「観測から未知量の範囲を知りたい」なら例07、「時間切れでも使える候補が欲しい」なら例15から読める。各例はヘッダと組み合わせて単独で動く。

## 1. 何を解くライブラリか？

1 Lの飲料を何種類ずつ作るか、どの経路に何トンの荷物を流すかなど、**分けられる量を、条件の範囲内で選ぶ**問題を扱う。原料・費用・利益などが「量 × 既知の係数」の足し算で書ければ、いくつもの条件を同時に考えられる。

たとえばAの利益が3万円/L、Bが2万円/Lなら、生産量を $x,y$ Lとして利益は $3x+2y$ 万円。合計は4 Lまで、Aは2 Lまでなら、Aを2 L、Bを2 L作って利益10万円となる。これが一番良いことは、 $3x+2y=2(x+y)+x\le2\times4+2=10$ からも分かる。

### 目的関数と制約

求めたいのは、次の目的関数が最大または最小になる量の組である。

$$f(x)=b+\sum_ {j=0}^{n-1}c_ {j}x_ {j}$$

| 記号 | 意味 |
|---|---|
| $n$、 $j$ | 決める量が $n$ 個あり、 $j$ はその番号。コードに合わせて0から $n-1$ まで数える。 |
| $x$、 $x_ {j}$ | $x$ は選んだ量を順番に並べたもの。 $x_ {j}$ はそのうち番号 $j$ の量で、小数も取れる。 |
| $c_ {j}$ | 番号 $j$ の量を1単位増やしたとき、目的に加わる額。利益・費用・誤差の重みなど、問題を作る側が決める値。 |
| $b$ | 量にかかわらず1回だけ加える固定額。省略すると0。 |
| $\sum$、 $f(x)$ | $\sum$ は指定した番号の項をすべて足す記号。 $f(x)$ は固定額も含めて1つの計画を採点した値。 |

利益なら最大化、費用なら最小化を選ぶ。各量には下限と上限を設けられる。さらに、量をまとめた合計にも条件を付けられる。

$$l_ {j}\le x_ {j}\le u_ {j},\qquad L_ {i}\le\sum_ {j=0}^{n-1}a_ {ij}x_ {j}\le U_ {i}$$

$l_ {j},u_ {j}$ は各変数の範囲。 $i$ は条件の番号、 $a_ {ij}$ は変数 $j$ の1単位が条件 $i$ の合計に寄与する量、 $L_ {i},U_ {i}$ はその合計の範囲を表す。この合計に対する条件1本を**行**と呼ぶ。左右の限界を等しくすれば等式、限界を片方だけ付ければ「以上」や「以下」になる。

条件を全部満たす計画を**実行可能解**、その中で目的値が最良の計画を**最適解**と呼ぶ。計画が複数あっても最良の値が同じことがある。「1台を丸ごと買う」のような整数条件をLPの外側で扱う方法を例16で示す。採否や個数をモデルに直接書く場合は、このLPを使う混合整数線形計画（MILP）ライブラリも選べる。未知量同士の掛け算も直接は書けない。一方、絶対値や段階料金の一部は変数を追加して線形の条件で表せる（例06・例12）。

## 2. APIリファレンス

クラスの完全名は `linear_programming::LinearProgram`。以下では `using LP = linear_programming::LinearProgram;` とする。メソッドの `ts` は係数の集まりを表す。表で `=` に続けて示した値が引数の既定値で、それ以外の引数は必須。`void` は戻り値なしを表す。

### 2.1 番号・上下限・係数列の共通規則

| 対象 | 指定方法と値の範囲 |
|---|---|
| 変数番号 `j`、行番号 `i` | ともに `int`。それぞれの追加順に0から数える独立した番号。変更メソッドには登録済みの番号を渡す。 |
| `LP::inf` | `static constexpr double` の正の無限大。下限なしは `-LP::inf`、上限なしは `LP::inf`。上下限は `lo <= hi` を満たし、下限を正の無限大、上限を負の無限大にはできない。等しい有限値は固定を意味する。 |
| 密な `ts` | 現時点の**全変数と同じ長さ**の数値列。番号順に係数を入れ、使わない変数は0とする。`std::array`、`std::vector`、`std::span` などの、要素が `bool` 以外の算術型である列に対応。数値だけをその場で書く例は `std::array{3, 2}`。 |
| 疎な `ts` | 要素型が `LP::Term` の列。`{{0, 3}, {1, 2}}` のような項リスト、`std::vector<LP::Term>` など。各項は `{変数番号, 係数}`。順不同で、同じ番号の係数は、加算で生じた丸め残差を補いながらまとめる。書かなかった番号の係数は0。`{}` は全係数0。 |
| 数値 | 係数や目的定数は有限値。NaNは使えない。重複係数の部分和、係数と座標の積、行和、目的値が `double` の有限範囲に収まる入力を用いる。既定の丸めモードで使い、コンパイル時に `-ffast-math` を付けない。 |

`LP::Term` の公開フィールドは `int var` と `double coef` で、メンバーに既定値の指定はない。`Term{j, c}` は変数 `j` に有限の係数 `c` を掛ける1項。`bool Term::operator==(const Term& other) const` は、自分と引数 `other` の番号・係数が両方とも等しいと `true` を返す。係数の比較に許容差は設けない。

### 2.2 モデル・変数・制約行を作る

| 宣言に対応する呼び方 | 引数、効果、戻り値 |
|---|---|
| `explicit LP(int count = 0)` | `count >= 0` 個の変数を持つモデルを構築する。各変数は0以上・上限なし、初期の目的係数と定数は0。コンストラクタに戻り値はない。 |
| `int add_var(double lo = 0, double hi = LP::inf)` | 区間 `[lo,hi]` の変数を1個追加し、新しい変数番号を返す。既存の行と目的における新変数の係数は0。自由変数は `add_var(-LP::inf, LP::inf)`。 |
| `int add_row(ts, double lo, double hi)` | `ts` が表す合計の下限を `lo`、上限を `hi` とする制約を追加し、新しい行番号を返す。 |
| `int add_le(ts, double rhs)` | 合計が右辺 `rhs` 以下という行を追加し、行番号を返す。`rhs` は上限なので有限値または `LP::inf`。 |
| `int add_ge(ts, double rhs)` | 合計が `rhs` 以上という行を追加し、行番号を返す。`rhs` は下限なので有限値または `-LP::inf`。 |
| `int add_eq(ts, double rhs)` | 合計が有限の `rhs` に等しい行を追加し、行番号を返す。 |

`ts` を取る関数は型を推論するテンプレートで、波括弧だけで渡す場合の既定の型は `std::initializer_list<LP::Term>`。係数は呼び出し時に取り込まれ、入力配列を後で変更しても以前の登録内容は変わらない。

### 2.3 目的を指定する・モデルを編集する

| 呼び方 | 引数、効果、戻り値 |
|---|---|
| `void maximize(ts, double off = 0)` | `ts` の加重和に有限の目的定数 `off` を加えた値を最大化する。目的係数全体・定数・向きを一度に設定する。 |
| `void minimize(ts, double off = 0)` | 同じ引数で最小化する。`minimize({})` は目的を定数0に戻し、条件を満たす点の存在だけを調べるのに使える。 |
| `bool set_objective_coefficient(int j, double c)` | 番号 `j` の目的係数を有限値 `c` に置き換える。他の係数・目的定数・向きを引き継ぐ。値が変わった場合、または重複項の合算で生じたこの係数の丸め情報を解除した場合に `true`。同じ値で、この情報もなければ `false`。 |
| `void set_objective_offset(double off)` | 目的定数を有限値 `off` に置き換える。全計画の目的値に同じ定数が加わるので点数の順位は変わらない。 |
| `void set_var_bounds(int j, double lo, double hi)` | 変数 `j` の範囲全体を `[lo,hi]` にする。`lo == hi` でその値に固定できる。 |
| `bool set_row_bounds(int i, double lo, double hi)` | 行 `i` の合計の範囲を `[lo,hi]` にする。係数は維持する。片側制約・等式・両側制約の間の切り替えもできる。両端とも以前と同じなら `false`、変われば `true`。 |
| `bool set_rhs(int i, double rhs)` | 行 `i` の有限な右辺を `rhs` にする。対象は**片側だけ有限の行または等式**。向きや等号は維持する。右辺が変われば `true`、同じなら `false`。相異なる両端が有限の行、両端とも制限なしの行には `set_row_bounds` を使う。 |
| `bool set_row_terms(int i, ts)` | 行 `i` の**左辺全体**を新しい係数列 `ts` に置き換える。その行の上下限は維持する。新旧とも重複項の合計を正確に表せ、整理後の項列が等しい場合は `false`。それ以外は行を置き換えて `true`。 |

これらの `bool` は、指定内容を更新したかを表す。更新後の解の有無や最適性は `Result` で確認する。例えば、以前の最適点を残したまま行の範囲を狭めれば、更新は `true` でも、条件を検証したうえで `Optimal` を引き継げる。`set_var_bounds` と `set_objective_offset` の戻り値は `void`。

編集後は同じモデルで `solve` を再度呼べる。以前返された結果はその時点のコピーで、新しいモデルで使うには改めて条件を確かめる。

### 2.4 候補を渡す・求解を開始または再開する

| 呼び方 | 引数、効果、戻り値 |
|---|---|
| `bool offer_solution(std::span<const double> x)` | `x` は元の単位・変数番号順の候補。`std::vector<double>` や `std::array<double, N>` も渡せる。長さ・値の有限性・変数域・全制約・目的値を検査し、通れば `true`、失敗なら `false`。劣る候補でも実行可能なら `true`。最適・非有界の確定点を保ち、探索中はより良い候補を保持する。 |
| `LP::Result solve()` | 引数なし。`solve(LP::Options{})` と同じ。時間制限を設けず、目的境界を要求せずに解く。 |
| `LP::Result solve(LP::Options options)` | 下表の設定を値渡しして解く。返すのは現在の終了状態と、取得できた候補・目的境界。`TimeLimit` 後は同じモデル上で呼び直すと利用可能な途中状態から続けられる。 |

`LP::Clock` は `std::chrono::steady_clock` の別名。`LP::Options` の公開フィールドは次の3つである。

| フィールド | 型・既定値 | 指定できる値と意味 |
|---|---|---|
| `time_limit_us` | `std::int64_t`、`-1` | `-1` は相対制限なし。0以上はこの1回の予算をマイクロ秒で指定。`0` は新規探索をせず、取得済みの結果や候補を読む用途に使える。 |
| `deadline` | `std::optional<LP::Clock::time_point>`、`std::nullopt` | 未指定なら絶対締切なし。指定するなら同じ時計の時刻。相対制限と併用すると早い方を使う。過ぎた時刻を再指定しても新しい計算時間は得られない。 |
| `want_bound` | `bool`、`false` | `true` なら検証済みの有限な目的境界の計算を要求する。`false` なら結果の境界は空。計算を要求しても値が得られるとは限らない。 |

締切の確認は処理の区切りで行うため、指定時刻を過ぎて戻ることがある。モデル編集直後に予算0で読んだときは、以前の解が再検査待ちで返らない場合もある。

### 2.5 結果・終了状態・デバッグ表示

| 型とフィールド | 値の読み方 |
|---|---|
| `LP::Result::status` | `LP::Status`。呼び出しの終了理由。`solve` が設定する。意味は次表。 |
| `LP::Result::feasible` | `std::optional<LP::Solution>`。元のモデルで検査済みの点を返せるときに値を持つ。`if (r.feasible)` で確認してから読む。 |
| `LP::Result::objective_bound` | `std::optional<double>`。最大化なら上界、最小化なら下界。目的定数込み。`Optimal` または `TimeLimit` で、要求され、有限の値を検証できたときにだけ値を持つ。候補の有無とは独立。同じ変数の目的係数を合算した最終値に丸めが残る場合は、要求しても境界は空になる。 |
| `LP::Solution::x` | `std::vector<double>`。元の変数順の量で長さは変数数。`x[j]` が番号 `j` の値。 |
| `LP::Solution::objective` | `double`。この `x` の目的値で定数を含む。最適性を判断するには `status` も読む。 |

`Result` と `Solution` は求解側で内容を設定して返す集成体であり、上記のフィールドに利用者が指定する引数の既定値はない。目的値0・境界値0も有効な数値で、`std::nullopt` は値がないことを表す。

| `enum class LP::Status` の値 | 解釈と次の扱い |
|---|---|
| `Optimal` | 数値検査の許容範囲内で最適性を確認し、`feasible` にその解がある。要求した境界が空のことはある。 |
| `TimeLimit` | 今回の時間で結論に届かなかった。実行可能解があれば利用でき、なければ実行可能性も未確定。 |
| `Infeasible` | 条件をすべて満たす点が存在しないことを確認した。候補・境界とも空。 |
| `Unbounded` | 条件を満たしたまま目的をどこまでも改善できる。`feasible` は検査に使った実行可能な出発点。改善方向そのものは返さない。 |
| `NumericalFailure` | 数値の検算や反復上限などにより結論を確定できなかった。候補が残ることはある。実行不可能・非有界の判定には使えない。 |

`linear_programming` 名前空間には次の3つの表示演算子があり、通常は `std::cout << r` や `std::cerr << r` と書けば見つかる。いずれも必須の第1引数 `os` は出力先、第2引数は表示対象。戻り値は同じ `std::ostream&` で、改行は呼び出し側が付ける。

| シグネチャ（`LP` は上記の略記） | 第2引数と表示 |
|---|---|
| `std::ostream& operator<<(std::ostream& os, LP::Status status)` | 状態を列挙子名で出す。例は `TimeLimit`。 |
| `std::ostream& operator<<(std::ostream& os, const LP::Solution& solution)` | 目的値と変数列を出す。`x` は先頭20個まで、残りは `... (+件数)`。元のベクトルには全要素がある。 |
| `std::ostream& operator<<(std::ostream& os, const LP::Result& result)` | `status`、`objective_bound`、`feasible` を1行で出す。任意項目が空なら `none`。 |

候補を検査するときの通常の許容幅は、入力単位で評価した値 $v$ に対して $10^{-8}+10^{-10}\lvert v\rvert$。出力された小数を整数に丸めると制約を破ることがある。整数問題で探索範囲を切り捨てる用途には、例16のように `objective_bound` を使う。

## 3. ユースケース

各例のコードを `main.cpp` にコピーし、同じディレクトリに `linear_program_v14.hpp` を置く。次のコマンドでビルドし、「入力例」の内容を標準入力に渡す。入力は各例に記載した範囲内の数値を想定する。出力の小数はC++ストリームの既定の書式で表示する。入力例と異なる条件で最適解を確定できない場合は、各コードに示した終了状態などを出す。最適な配分が複数あれば、そのうちの一つが返る。

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-expansion-to-defined main.cpp -o example
./example
```

| 取り組みたい問題 | 掲載例 |
|---|---|
| 量を決めて利益を上げる・費用を下げる | 01 複数資源での生産、02 品質帯を守る配合、03 容量付き輸送、04 在庫と時刻別の購入 |
| 不確実なデータを扱う | 05 最悪時の報酬、06 外れ値を含む直線当てはめ、07 観測と両立する範囲、08 矛盾する観測の特定 |
| 目標・締切・料金を式にする | 09 未達に重みのある配分、10 工程の短縮、11 設備変更後の再計画、12 段階料金 |
| 数量以外を求める・他の探索と組み合わせる | 13 最大内接円、14 二つの目的の優先順位、15 持ち込み解と締切、16 整数探索の枝刈り |
| モデルを組み替えて解く | 17 成果と消費の比、18 開設費を伴う設備選択 |


### 01　複数の資源を使う生産計画

2種類の製品A、Bを連続量で作る。AもBも作業時間を1時間/L使い、材料はAが2 kg/L、Bが1 kg/L使う。入力の時間・材料・単位利益から、最大利益と生産量を求める。例ではAを2 L、Bを4 L作ると作業6時間・材料8 kgをちょうど使い、利益は14になる。

**入力形式**　`時間の上限 材料の上限 Aの単位利益 Bの単位利益`。上限は非負。出力は最大利益、次の行にAとBの量。

**入力例**

```text
6 8 3 2
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <array>
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    double hours, material, gain_a, gain_b;
    std::cin >> hours >> material >> gain_a >> gain_b;

    LP model(2);                              // 変数0がA、1がB。いずれも0以上で端数を許す
    model.add_le(std::array{1, 1}, hours);     // AとBの量を足した値が作業時間以下
    model.add_le(std::array{2, 1}, material);  // Aは材料を2倍使う。密な配列は変数番号順
    model.maximize(std::array{gain_a, gain_b});  // 単位利益×生産量の合計を最大にする

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& plan = *result.feasible;  // Optimalなら実行可能な最適計画が入っている
    std::cout << plan.objective << '\n';  // 定数込みの最大利益
    std::cout << plan.x[0] << ' ' << plan.x[1] << '\n';  // 作成順にA、Bの量
}
```

**出力例**

```text
14
2 4
```


### 02　配合量をそろえ、濃度を範囲内に収める

AとBを混ぜて一定量の飲料を作る。各原液の成分量は1 L当たりいくらと分かっている。濃度の範囲に総量を掛ければ、混合後の成分の総量に対する上下限になる。Aが安い例ではBを2.5 Lだけ使うと下限3 g/Lに届き、固定配送費を含めて17になる。

**入力形式**　1行目は `総量(L) 濃度下限 濃度上限 固定配送費`、2行目は `Aの成分(g/L) Bの成分(g/L) Aの単価 Bの単価`。総量は正、下限 ≤ 上限。出力は費用と配合量。

**入力例**

```text
10 3 4 2
2 6 1 3
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <array>
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    double liters, low, high, delivery;
    double content_a, content_b, price_a, price_b;
    std::cin >> liters >> low >> high >> delivery;
    std::cin >> content_a >> content_b >> price_a >> price_b;

    LP model(2);  // 番号0はAの量、1はBの量。ともに非負
    model.add_eq(std::array{1, 1}, liters);  // 混合量を注文の総量に一致させる
    const std::array content{content_a, content_b};
    model.add_row(content, low * liters, high * liters);  // 成分の総量をグラムの上下限で制約する
    model.minimize(std::array{price_a, price_b}, delivery);  // どの配合でも配送費は1回かかる

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }
    std::cout << *result.feasible << '\n';  // Solutionから費用とA、Bの量をまとめて表示
}
```

**出力例**

```text
{objective=17, x=[7.5, 2.5]}
```


### 03　経路の下限・上限を守る最小費用輸送

各地点で「出ていく量 − 入ってくる量」を指定し、輸送費が最小になる各道路の流量を決める。例では地点0から地点2へ5トンを届ける。安い迂回路は3トンまでなので、残り2トンは直送し、費用は14になる。

**入力形式**　先頭に `地点数 n 道路数 m`、次に各地点の差し引き供給量 `n` 個（需要は負）。次の `m` 行は `出発点 到着点 最低流量 容量 単価`。地点番号は0始まり、流量範囲は非負。出力は総費用と、道路の入力順の流量。

**入力例**

```text
3 3
5 0 -5
0 1 0 3 1
1 2 0 4 1
0 2 0 5 4
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>
#include <vector>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    int n, m;
    std::cin >> n >> m;
    std::vector<double> supply(n), cost(m);
    for (double& value : supply) std::cin >> value;

    LP model;  // 道路を読みながら、流量を表す変数を順に作る
    std::vector<std::vector<LP::Term>> balance(n);  // 地点ごとの「変数番号と係数」のリスト
    for (int e = 0; e < m; ++e) {
        int from, to;
        double lower, upper;
        std::cin >> from >> to >> lower >> upper >> cost[e];

        const int flow = model.add_var(lower, upper);  // 道路の最低流量と容量を独立に指定
        balance[from].push_back({flow, 1});  // この流量は出発地点の出荷量に加わる
        balance[to].push_back({flow, -1});   // 到着地点では入荷量として引く
    }
    for (int i = 0; i < n; ++i) {
        model.add_eq(balance[i], supply[i]);  // 出荷量−入荷量を指定値に合わせる
    }
    model.minimize(cost);  // 道路の番号順に単価を渡し、輸送費の総和を最小化する

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& plan = *result.feasible;  // 以降は最適な流量計画を読む
    std::cout << plan.objective << '\n';  // 全道路の費用の合計
    for (int e = 0; e < m; ++e) {
        if (e != 0) std::cout << ' ';
        std::cout << plan.x[e];  // 道路を読んだ順番が、そのまま変数番号
    }
    std::cout << '\n';
}
```

**出力例**

```text
14
3 3 2
```


### 04　買う時刻と在庫を同時に決める

時間帯ごとに電気を買い、その時間の需要を賄い、残量を蓄電池に持ち越す。各時刻の残量を変数にすれば、購入が後の時間帯に与える効果も書ける。充放電損失はなく、売電はしない。入力例では安い最初の時間帯に3を買って2を貯め、料金8の時間帯を購入ゼロで切り抜ける。

**入力形式**　`時間帯数 T 電池容量 初期残量 最終残量`、続く `T` 行が `需要 購入上限 単価`。`T >= 1`、需要・上限は非負、両残量は電池容量の範囲内。出力は最小費用と各時間帯の購入量。

**入力例**

```text
3 3 0 0
1 3 2
2 3 8
1 3 1
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>
#include <vector>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    int periods;
    double capacity, initial, final_stock;
    std::cin >> periods >> capacity >> initial >> final_stock;

    LP model;  // 購入量と各時刻の残量を同じモデル内の変数にする
    int previous = model.add_var(initial, initial);  // 開始時の在庫は初期値に固定
    std::vector<int> purchases;
    std::vector<LP::Term> bill;  // 費用が発生する購入量の項だけを登録する

    for (int t = 0; t < periods; ++t) {
        double demand, limit, price;
        std::cin >> demand >> limit >> price;

        const int buy = model.add_var(0, limit);      // この時間帯に買える範囲
        const int next = model.add_var(0, capacity);  // 時間帯終了時の残量の範囲
        // 開始残量＋購入−終了残量＝需要
        model.add_eq({{previous, 1}, {buy, 1}, {next, -1}}, demand);
        bill.push_back({buy, price});  // 購入量だけにこの時刻の単価を掛ける
        purchases.push_back(buy);
        previous = next;
    }
    model.set_var_bounds(previous, final_stock, final_stock);  // 最後に必要な在庫を残す
    model.minimize(bill);  // 時間帯を通じた電気料金を最小にする

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& plan = *result.feasible;  // 購入量・残量を含む最適計画
    std::cout << plan.objective << '\n';  // 最小料金
    for (int t = 0; t < periods; ++t) {
        if (t != 0) std::cout << ' ';
        std::cout << plan.x[purchases[t]];  // 購入量の変数番号を使い、残量と取り違えない
    }
    std::cout << '\n';
}
```

**出力例**

```text
7
3 0 1
```


### 05　相手の選び方に備えて最悪時の平均報酬を最大にする

自分はAかBを一定の確率で選び、相手はいずれか一つの作戦を選ぶ。相手は確率を知っていても自分の今回の抽選結果は見えないとする。作戦ごとの平均報酬より小さい値を変数にし、それを最大化すると、最悪の作戦に対する保証が最も高くなる。例では半々にすれば、どちらの作戦でも平均5になる。

**入力形式**　相手の作戦数 `m >= 1`。続く `m` 行は `Aの報酬 Bの報酬`。負の報酬も可。出力は保証する平均報酬、次の行にAとBを選ぶ確率。

**入力例**

```text
2
8 2
2 8
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    int m;
    std::cin >> m;

    LP model;  // 自分の選択確率と、保証する報酬を決める
    const int a = model.add_var(0, 1);  // Aを選ぶ確率
    const int b = model.add_var(0, 1);  // Bを選ぶ確率
    const int guarantee = model.add_var(-LP::inf, LP::inf);  // 全作戦が赤字でも解けるよう負値を許す
    model.add_eq({{a, 1}, {b, 1}}, 1);  // 確率の和は1

    for (int i = 0; i < m; ++i) {
        double reward_a, reward_b;
        std::cin >> reward_a >> reward_b;
        // この作戦の平均報酬 ≥ 保証値
        model.add_ge({{a, reward_a}, {b, reward_b}, {guarantee, -1}}, 0);
    }
    model.maximize({{guarantee, 1}});  // すべての作戦に共通して保証できる値を最大化

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& plan = *result.feasible;  // 元の変数番号で確率を取り出せる
    std::cout << plan.objective << '\n';  // 最大にできた最悪時の平均報酬
    std::cout << plan.x[a] << ' ' << plan.x[b] << '\n';  // 自分が用いる確率分布
}
```

**出力例**

```text
5
0.5 0.5
```


### 06　外れ値を含む測定から直線を当てはめる

時刻と測定値から、予測値＝傾き×時刻＋切片という直線を求める。上下どちらへの外れも同じように数え、各点でのずれの絶対値を合計する。入力例の5点のうち4点は傾き2・切片1の直線上にあり、残る点だけ5ずれる。結果は傾き、切片、誤差の合計で確認できる。

**入力形式**　点数 `n >= 1`、続く `n` 行が `時刻 測定値`。測定値・時刻・傾き・切片に負を許す。一意に決まらない入力では最適な直線の一つを返す。

**入力例**

```text
5
0 1
1 3
2 5
3 7
2 10
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>
#include <vector>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    int n;
    std::cin >> n;

    LP model;  // 直線のパラメータと、測定点ごとの誤差を一緒に選ぶ
    const int slope = model.add_var(-LP::inf, LP::inf);  // 傾きは正負どちらも許す
    const int intercept = model.add_var(-LP::inf, LP::inf);  // 切片も自由変数
    std::vector<LP::Term> loss;  // 誤差の合計に入れる項を蓄える

    for (int i = 0; i < n; ++i) {
        double time, measured;
        std::cin >> time >> measured;

        const int error = model.add_var();  // この測定点の絶対誤差。下限は0
        model.add_le({{slope, time}, {intercept, 1}, {error, -1}}, measured);  // 予測−測定 ≤ 誤差
        model.add_ge({{slope, time}, {intercept, 1}, {error, 1}}, measured);   // 測定−予測 ≤ 誤差
        loss.push_back({error, 1});  // 各点の誤差を同じ重みで数える
    }
    model.minimize(loss);  // 正の費用を付けると各誤差が必要最小限まで下がる

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& line = *result.feasible;  // 検証された直線と各点の誤差
    std::cout << line.x[slope] << ' ' << line.x[intercept]  // 傾きと切片
              << ' ' << line.objective << '\n';              // 全測定点の絶対誤差の合計
}
```

**出力例**

```text
2 1 5
```


### 07　合計の観測から、一つの量の可能範囲を求める

AとBの合計しか測れず、Bには既知の上限がある。Aの最小・最大を別々に求め、精密な再測定で合計の範囲を更新する。例ではBが最大2、総量4～5のため、Aは2～5。再測定で総量が4.5に定まるとAは2.5～4.5に絞られる。

**入力形式**　`Bの上限 最初の総量下限 最初の総量上限 新しい総量下限 新しい総量上限`。すべて非負で、各下限 ≤ 対応する上限。各行にAの最小・最大を出力。

**入力例**

```text
2 4 5 4.5 4.5
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    double b_limit, low, high, new_low, new_high;
    std::cin >> b_limit >> low >> high >> new_low >> new_high;

    LP model;  // 測れていないA、Bを連続量として持つ
    const int a = model.add_var();  // Aは0以上
    const int b = model.add_var(0, b_limit);  // Bは既知の上限まで
    // 再測定で更新できるよう行番号を保存
    const int total = model.add_row({{a, 1}, {b, 1}}, low, high);

    for (int round = 0; round < 2; ++round) {
        if (round == 1) {
            model.set_row_bounds(total, new_low, new_high);  // 同じ合計に対する最新の観測区間
        }

        model.minimize({{a, 1}});  // Aの最小値を調べる
        const auto lower = model.solve();  // 最小化の結果を独立した値として保存
        model.maximize({{a, 1}});  // 制約を共有し、目的の向きだけを変える
        const auto upper = model.solve();  // Aの最大値を調べる

        // 両端とも確認する
        if (lower.status != LP::Status::Optimal || upper.status != LP::Status::Optimal) {
            std::cout << lower.status << ' ' << upper.status << '\n';  // 確定しなかった理由を出す
            return 0;
        }
        std::cout << lower.feasible->objective << ' '   // 条件を満たす最小のA
                  << upper.feasible->objective << '\n';  // 条件を満たす最大のA
    }
}
```

**出力例**

```text
2 5
2.5 4.5
```


### 08　順次届く時計の観測で、最初に矛盾した記録を探す

複数の時計の進み方を基準時計との差で表す。観測は「時計Bの値 − 時計Aの値がこの範囲」という形。記録を順に追加して、まとめて説明できなくなる最初の行を探す。例の最初の2記録では時計2と0の差は3～5。3番目の「6～7」が加わると両立しない。特定できるのは最初に矛盾する記録の集合で、誤っている時計の特定まではできない。

**入力形式**　`時計数 n 記録数 m`、続く `m` 行は `A B 差の下限 差の上限`。`n >= 1`、番号は0始まり、下限 ≤ 上限。矛盾があれば1始まりの記録番号、最後まで整合すれば `consistent`。

**入力例**

```text
3 3
0 1 2 3
1 2 1 2
0 2 6 7
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    int n, m;
    std::cin >> n >> m;

    LP model(n);  // 時計の番号と変数番号を一致させる
    model.set_var_bounds(0, 0, 0);  // 時計0を原点にして相対的なずれを測る
    for (int j = 1; j < n; ++j) {
        model.set_var_bounds(j, -LP::inf, LP::inf);  // 他の時計は基準より進んでも遅れてもよい
    }
    model.minimize({});  // 目的を定数0とし、全記録を満たす点の存在を問う

    for (int record = 1; record <= m; ++record) {
        int a, b;
        double low, high;
        std::cin >> a >> b >> low >> high;

        model.add_row({{b, 1}, {a, -1}}, low, high);  // 時計B−時計Aの測定範囲を追加
        const auto result = model.solve();  // 記録を1本追加するごとに同じモデルを解く
        if (result.status == LP::Status::Infeasible) {  // 矛盾が確定した場合だけ番号を出す
            std::cout << "conflict " << record << '\n';
            return 0;
        }
        if (result.status != LP::Status::Optimal) {  // 数値的に未確定なら矛盾と決めつけない
            std::cout << result.status << '\n';  // 確定できなかった理由
            return 0;
        }
    }
    std::cout << "consistent\n";
}
```

**出力例**

```text
conflict 3
```


### 09　不足が避けられない日に、損失の大きい需要を優先する

限られた水を複数の区画に配る。注文量をすべて満たすことは必須とせず、不足1 L当たりの損失を区画ごとに決める。例では需要の合計10 Lに対して水は7 L。損失が大きい区画に4 Lすべて渡し、もう一方の3 Lだけを不足にすると損失は6になる。

**入力形式**　`区画数 n 水の総量`、続く `n` 行は `需要 不足1 Lの損失`。水と需要は非負、損失単価は正。出力は総損失、続いて各区画の `配分量 不足量`。

**入力例**

```text
2 7
6 2
4 5
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>
#include <vector>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    int n;
    double available;
    std::cin >> n >> available;

    LP model;  // 配分量と不足量を区画ごとに決める
    std::vector<int> delivered(n), missing(n);
    std::vector<LP::Term> water, loss;  // 水の総量を数える項と不足を採点する項

    for (int j = 0; j < n; ++j) {
        double demand, penalty;
        std::cin >> demand >> penalty;

        delivered[j] = model.add_var();  // 実際に渡す水量は0以上
        missing[j] = model.add_var();    // 渡せなかった量も0以上
        model.add_eq({{delivered[j], 1}, {missing[j], 1}}, demand);  // 配分＋不足＝区画の需要
        water.push_back({delivered[j], 1});  // 配った水だけ在庫を消費
        loss.push_back({missing[j], penalty});  // 区画ごとに異なる重みで不足を数える
    }
    model.add_le(water, available);  // 全区画への配分は供給量まで
    model.minimize(loss);  // 避けられない不足のうち、損失が最小になるものを選ぶ

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& plan = *result.feasible;  // 最適な給水計画を読む
    std::cout << plan.objective << '\n';  // 全区画の損失を合計した値
    for (int j = 0; j < n; ++j) {
        // 配分量、不足量の順
        std::cout << plan.x[delivered[j]] << ' ' << plan.x[missing[j]] << '\n';
    }
}
```

**出力例**

```text
6
3 3
4 0
```


### 10　工程をどれだけ短縮すれば、追加費用を抑えて締切を守れるか

工程を矢印で結び、各工程の前後の出来事に時刻を付ける。短縮量を変数にすれば「後の時刻 − 前の時刻 ＋ 短縮量 ≥ 通常の所要時間」と書ける。複数の工程が合流する地点では、すべての先行工程が終わるまで後続工程を始められない。例では合計9時間を5時間に縮める。安い工程を3時間、もう一方を1時間縮め、費用は6。

**入力形式**　`出来事の数 n 工程数 m 締切`、続く `m` 行は `前の番号 後の番号 通常時間 短縮上限 1時間短縮する費用`。始点は0、終点は `n-1`。工程は始点から終点へ向かう循環のない網で、`n >= 2`。締切は非負、短縮上限は0以上通常時間以下、費用は正。出力は総費用と各工程の短縮量。

**入力例**

```text
3 2 5
0 1 5 3 1
1 2 4 2 3
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>
#include <vector>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    int n, m;
    double deadline;
    std::cin >> n >> m >> deadline;

    LP model(n);  // 最初のn変数は出来事の時刻。0より前には始めない
    model.set_var_bounds(0, 0, 0);  // 始点の時刻を0に固定
    model.set_var_bounds(n - 1, 0, deadline);  // 終点は締切までに到達する
    std::vector<int> reductions(m);
    std::vector<LP::Term> expense;  // 短縮にかかる費用を目的にする

    for (int i = 0; i < m; ++i) {
        int from, to;
        double duration, limit, unit_cost;
        std::cin >> from >> to >> duration >> limit >> unit_cost;

        reductions[i] = model.add_var(0, limit);  // 工程ごとの許容短縮量
        // 前後の時刻差は短縮後の所要時間以上
        model.add_ge({{to, 1}, {from, -1}, {reductions[i], 1}}, duration);
        expense.push_back({reductions[i], unit_cost});  // 短縮した分だけ費用を計上
    }
    model.minimize(expense);  // 締切を満たす範囲で追加費用を最小化

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& plan = *result.feasible;  // 終了時刻と短縮量を含む計画
    std::cout << plan.objective << '\n';  // 最小の追加費用
    for (int i = 0; i < m; ++i) {
        if (i != 0) std::cout << ' ';
        std::cout << plan.x[reductions[i]];  // 工程の入力順で短縮量を取り出す
    }
    std::cout << '\n';
}
```

**出力例**

```text
6
3 1
```


### 11　設備仕様と売価が更新されたときに再計画する

Aは最大2 L、Bは在庫の許すだけ作れる。Bの原料消費は1 kg/L、利益は2/Lで一定。Aの原料消費・利益、工場の原料在庫、固定費は日によって変わる。2日分を比較すると、初日はAとBが2 Lずつで利益10。翌日はAを2 L、Bを1 Lに変え、固定費を引いて利益11になる。

**入力形式**　2行それぞれが `在庫(kg) Aの原料消費(kg/L) Aの単位利益 固定費`。在庫・固定費は非負、原料消費は正。初日と翌日の結果の間に、左辺・右辺・Aの単位利益のどれを更新したかを表示する。固定費は別に、目的全体に共通の定数として設定する。

**入力例**

```text
4 1 3 0
5 2 5 1
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    double stock, rate, profit, fixed_cost;
    std::cin >> stock >> rate >> profit >> fixed_cost;

    LP model;  // 2日とも同じ製品の変数と同じ原料制約を使う
    const int a = model.add_var(0, 2);  // 製品Aの生産量
    const int b = model.add_var();  // 製品Bは原料の範囲内で生産できる
    const int material = model.add_le({{a, rate}, {b, 1}}, stock);  // 後で更新するため行番号を保存
    model.maximize({{a, profit}, {b, 2}}, -fixed_cost);  // 固定費は利益から1回引く
    std::cout << model.solve() << '\n';  // 初日の結果全体を表示

    std::cin >> stock >> rate >> profit >> fixed_cost;
    // 左辺全体を渡す。項の並びや重複を整理して、同じ行ならfalseが返る。
    const bool terms = model.set_row_terms(material, {{a, rate}, {b, 1}});
    const bool rhs = model.set_rhs(material, stock);              // 原料在庫の更新
    const bool price = model.set_objective_coefficient(a, profit); // Aの単位利益の更新
    std::cout << std::boolalpha << "terms=" << terms << " rhs=" << rhs
              << " price=" << price << '\n';
    model.set_objective_offset(-fixed_cost);  // 新しい固定費で目的定数を置き換える
    std::cout << model.solve() << '\n';  // 編集後の条件で解き直した結果を表示
}
```

**出力例**

```text
{status=Optimal, objective_bound=none, feasible={objective=10, x=[2, 2]}}
terms=true rhs=true price=true
{status=Optimal, objective_bound=none, feasible={objective=11, x=[2, 1]}}
```

翌日の入力を `4 1 3 1` に替えると、3項目とも `false` になる。それでも固定費は0から1に変わるので、生産量は2 Lずつのまま、報告される利益は10から9に下がる。

### 12　使用量に応じて単価が上がる二段階料金

拠点Aでは最初の一定量だけ安く、それを超えた分の単価が上がる。拠点Bは定額単価。合計注文をどちらへ配分するか決める。Aの使用量を $x$、切替量を $k$、前後の単価を $p,q$ とすると、Aの料金は $px$ と $pk+q(x-k)$ の大きい方。料金変数を両方の式以上にして最小化すれば、指定した段階料金になる。

**入力形式**　`注文量 切替量 k Aの前半単価 p Aの後半単価 q Bの単価`。量・単価は非負で `p <= q`。例では最初の2単位だけA、残り6単位をBに任せる。出力は総料金、次にA、Bの使用量。

**入力例**

```text
8 2 1 4 3
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    double demand, threshold, low_price, high_price, price_b;
    std::cin >> demand >> threshold >> low_price >> high_price >> price_b;

    LP model;  // AとBの使用量に加え、Aの請求額も変数にする
    const int a = model.add_var();  // Aに任せる量
    const int b = model.add_var();  // Bに任せる量
    const int fee = model.add_var();  // 単価が非負なので料金は0以上
    model.add_eq({{a, 1}, {b, 1}}, demand);  // 全注文をちょうど振り分ける
    model.add_ge({{fee, 1}, {a, -low_price}}, 0);  // 料金 ≥ 前半単価×Aの量
    const double intercept = (low_price - high_price) * threshold;
    model.add_ge({{fee, 1}, {a, -high_price}}, intercept);  // 料金 ≥ 切替後の直線が示す金額
    model.minimize({{fee, 1}, {b, price_b}});  // Aの料金を必要最小限にし、Bの料金も含める

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& plan = *result.feasible;  // 料金と拠点別の量を持つ最適計画
    std::cout << plan.objective << '\n';  // 両拠点の合計料金
    std::cout << plan.x[a] << ' ' << plan.x[b] << '\n';  // A、Bの使用量
}
```

**出力例**

```text
20
2 6
```


### 13　多角形の内側に置ける最大の円を求める

床の各壁について、内側が $ax+by\le c$ と分かっている。中心 $(u,v)$ から壁までの距離は、内側では $(c-au-bv)/\sqrt{a^2+b^2}$。中心からすべての壁まで半径 $r$ 以上あれば、円全体が収まる。壁の向きは入力で決まるので、平方根は既知の係数として計算できる。例は座標軸と $3x+4y=12$ に囲まれた直角三角形で、中心は $(1,1)$、最大半径は1。

**入力形式**　壁の数 `m`、続く `m` 行は `a b c`。内側は必ず `a*x+b*y <= c` 側で、`a,b` の少なくとも一方は非ゼロ。出力は中心の2座標と半径。

**入力例**

```text
3
-1 0 0
0 -1 0
3 4 12
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <cmath>
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    int m;
    std::cin >> m;

    LP model;  // 中心の2座標と半径を決める
    const int x = model.add_var(-LP::inf, LP::inf);  // 中心の横座標は負も許す
    const int y = model.add_var(-LP::inf, LP::inf);  // 中心の縦座標も同様
    const int radius = model.add_var();  // 半径は0以上

    for (int i = 0; i < m; ++i) {
        double a, b, c;
        std::cin >> a >> b >> c;
        const double length = std::hypot(a, b);
        model.add_le({{x, a}, {y, b}, {radius, length}}, c);  // 中心がこの壁から半径以上離れる条件
    }
    model.maximize({{radius, 1}});  // すべての壁に収まる中で半径を最大化

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& circle = *result.feasible;  // 検査済みの中心と半径
    std::cout << circle.x[x] << ' ' << circle.x[y] << ' '  // 中心の横座標と縦座標
              << circle.x[radius] << '\n';                  // 最大半径
}
```

**出力例**

```text
1 1 1
```


### 14　最低費用を基準に予算を決め、その中で排出量を最小にする

同じ荷物を通常便と低排出便に分ける。まず最低運賃を求め、そこに利用者が指定した追加予算を足して上限とし、次に排出量を最小化する。追加予算0なら最低費用の計画の中で排出が最小のものを選ぶ。例では最低費用10に4を上乗せすると、低排出便を2単位使えて排出量が25から17に下がる。

**入力形式**　1行目は `総荷量 追加予算`、2行目は `通常便運賃 低排出便運賃`、3行目は同順の単位排出量。ここでは各入力は0～1000の整数、荷量の配分は連続。出力は最低費用、続いて新しい最小排出量と2便の荷量。

**入力例**

```text
5 4
2 4
5 1
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <array>
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    double demand, extra;
    std::array<double, 2> fare{}, emission{};
    std::cin >> demand >> extra;
    std::cin >> fare[0] >> fare[1] >> emission[0] >> emission[1];

    LP model(2);  // 変数0が通常便、変数1が低排出便の荷量
    model.add_eq(std::array{1, 1}, demand);  // 合計の荷量を守る
    model.minimize(fare);  // まず料金だけを最小にする
    const auto cheapest = model.solve();  // 第1段階の最適計画
    if (cheapest.status != LP::Status::Optimal) {  // 最低費用の確認後に次段へ進む
        std::cout << cheapest.status << '\n';  // 確定できなければ状態を表示
        return 0;
    }

    const double base_cost = cheapest.feasible->objective;  // 追加予算を足す前の最低費用
    model.add_le(fare, base_cost + extra);  // 第1目的を制約へ移す。extraは許容する費用の増加
    model.minimize(emission);  // 第2段階では排出量が目的

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& clean = *result.feasible;  // 予算内で最も排出の少ない配分
    std::cout << base_cost << '\n';
    // 排出量、通常便、低排出便
    std::cout << clean.objective << ' ' << clean.x[0] << ' ' << clean.x[1] << '\n';
}
```

**出力例**

```text
10
17 3 2
```


### 15　締切が来たときに、手持ちの計画・改善結果・境界を読む

工場にすぐ使える計画を持ち込み、最初は予算0で保存済みの答えを見る。その後、1回当たりと全体の時間を設定して同じモデルを再開する。例の初期計画は利益5。時間を制限せず再開すると利益10に達し、どの計画も10を超えないことを表す上界も得られる。

**入力形式**　1行目は `原料在庫 Aの上限 初期A量 初期B量`（供給側の値は非負）。1 L当たり原料1、利益はAが3、Bが2。2行目は `1回の予算(μs) 全体の予算(ms) 最大呼び出し回数`。各時間は `-1` か0～1,000,000、回数は1以上。`-1` は該当する時間制限なし。時間制限を有効にした場合は実行環境で結果が変わる。

**入力例**

```text
4 2 1 1
-1 -1 3
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <array>
#include <chrono>
#include <cstdint>
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    double stock, limit_a, warm_a, warm_b;
    std::int64_t slice_us, total_ms;
    int max_calls;
    std::cin >> stock >> limit_a >> warm_a >> warm_b;
    std::cin >> slice_us >> total_ms >> max_calls;

    LP model(2);  // 番号0がA、1がB
    model.add_le({{0, 1}, {1, 1}}, stock);  // 2製品が使う原料の合計
    model.add_le({{0, 1}}, limit_a);  // Aだけの生産上限
    model.maximize({{0, 3}, {1, 2}});  // 生産量の組を利益で評価
    // 元の変数順。違反ならfalse
    const bool accepted = model.offer_solution(std::array{warm_a, warm_b});
    std::cout << std::boolalpha << accepted << '\n';

    LP::Options snapshot;  // 現在の候補だけを見る設定
    snapshot.time_limit_us = 0;  // 新たな探索をしない。候補がない場合にはfeasibleも空
    auto result = model.solve(snapshot);  // 初期候補を含む現在の状態を取り出す
    std::cout << result << '\n';  // Result全体。未取得の項目はnone

    LP::Options options;  // ここから再開用の予算を設定
    options.time_limit_us = slice_us;  // 各回の相対予算。-1なら相対制限なし
    options.want_bound = true;  // 最大化なので、計算できたときは上界も返す
    if (total_ms >= 0) {
        // 再開全体で共有する締切
        options.deadline = LP::Clock::now() + std::chrono::milliseconds(total_ms);
    }
    for (int call = 0; call < max_calls; ++call) {
        result = model.solve(options);  // 毎回同じモデルを使って中断地点から進める
        if (result.status != LP::Status::TimeLimit) break;  // 確定または数値失敗なら終了
        if (options.deadline && LP::Clock::now() >= *options.deadline) break;  // 共通締切で終了
        if (slice_us == 0) break;  // 時間ゼロの呼び直しでは探索が進まない
    }
    std::cout << result << '\n';  // 候補と上界の有無は独立。どちらもなくても有効な結果
}
```

**出力例**

```text
true
{status=TimeLimit, objective_bound=none, feasible={objective=5, x=[1, 1]}}
{status=Optimal, objective_bound=10, feasible={objective=10, x=[2, 2]}}
```


### 16　0–1ナップサックで、改善できない枝だけを落とす

各品は丸ごと入れるか入れないかの二択。外側で選択を列挙し、未決定の品に限って0～1の割合を許したLPを作る。分割を許すと選択肢が広がるので、その検証済み上界が既知の整数解以下なら、そこから先を調べても更新できない。例では重さ4と3を選ぶ価値13が整数最適で、全品を分割できる段階の上界14.5とは異なる。

**入力形式**　`品数 n 容量`、続く `n` 行は `重さ 価値`。小規模列挙用に `0 <= n <= 18`、重さ・価値・容量は0～10,000の整数とする。出力は丸ごとの品で実現できる最大価値。

**入力例**

```text
3 7
4 7
3 6
2 5
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <algorithm>
#include <iostream>
#include <vector>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    int n, capacity;
    std::cin >> n >> capacity;
    std::vector<int> weight(n), value(n);
    for (int j = 0; j < n; ++j) std::cin >> weight[j] >> value[j];

    LP model(n);  // 未決定の品を連続量として緩和する
    for (int j = 0; j < n; ++j) {
        model.set_var_bounds(j, 0, 1);  // 緩和中だけ端数を許す
    }
    model.add_le(weight, capacity);  // 選んだ分の総重量を制約
    model.maximize(value);  // 緩和した最大価値から、整数解に対する上界を得る
    LP::Options options;  // 枝ごとの求解設定
    options.want_bound = true;  // 枝刈りには検証済みの上界を要求する

    int best = 0;
    auto search = [&](auto&& self, int j, int used, int gain) -> void {
        best = std::max(best, gain);  // 未決定の品を全て外せば、現在のgainを整数解で達成できる
        if (j == n) return;

        const auto relaxed = model.solve(options);  // ここまでの固定条件を満たす緩和問題を解く
        if (relaxed.status == LP::Status::Infeasible) return;  // 緩和でも矛盾なら整数解も存在しない
        // 上界がなければ探索を続ける
        if (relaxed.objective_bound && *relaxed.objective_bound <= best) return;

        if (used + weight[j] <= capacity) {
            model.set_var_bounds(j, 1, 1);  // この枝では品jを丸ごと入れる
            self(self, j + 1, used + weight[j], gain + value[j]);
        }
        model.set_var_bounds(j, 0, 0);  // 別の枝では品jを外す
        self(self, j + 1, used, gain);
        model.set_var_bounds(j, 0, 1);  // 親に戻る前に、この変数を未決定へ戻す
    };

    search(search, 0, 0, 0);
    std::cout << best << '\n';
}
```

**出力例**

```text
13
```


### 17　固定消費を含む「成果 ÷ エネルギー」を最大化する

2種類の実験A、Bを何時間ずつ動かすか決め、単位エネルギー当たりの成果を最大にしたい。実行時間を $x,y$、必ずかかる固定消費を $F>0$、1時間当たりの消費を $e,h$ とすると総消費は $D=F+ex+hy$。比をそのまま目的に入れる代わりに $t=1/D$、 $u=xt$、 $v=yt$ と置く。すると $Ft+eu+hv=1$。単位成果が $p,q$ なら目的は $pu+qv$ という一次式になる。元の時間制約も両辺に $t$ を掛ければよい。

**入力形式**　`総時間上限 Bの時間上限 固定消費 Aの単位成果 Bの単位成果 Aの単位消費 Bの単位消費`。固定消費は正、他は非負の有限値。出力は最良の効率、次にA、Bの元の実行時間。例では成果42、消費16なので効率2.625。

**入力例**

```text
6 2 6 6 9 2 1
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <iostream>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    double time_cap, b_cap, fixed, gain_a, gain_b, energy_a, energy_b;
    std::cin >> time_cap >> b_cap >> fixed >> gain_a >> gain_b >> energy_a >> energy_b;

    LP model;  // 変換後の3変数を使う。固定消費は正なので元の分母も正
    const int u = model.add_var();  // Aの時間を総消費で割った値
    const int v = model.add_var();  // Bの時間を総消費で割った値
    const int t = model.add_var();  // 総消費の逆数
    model.add_eq({{u, energy_a}, {v, energy_b}, {t, fixed}}, 1);  // 元の総消費をその総消費で割ると1
    model.add_le({{u, 1}, {v, 1}, {t, -time_cap}}, 0);  // x+y ≤ 総時間上限を変換
    model.add_le({{v, 1}, {t, -b_cap}}, 0);  // Bの元の上限も同じ倍率で変換
    model.maximize({{u, gain_a}, {v, gain_b}});  // 「総成果÷総消費」に等しい線形目的

    // 現在の制約と目的で、時間制限を付けずに解く。
    const auto result = model.solve();
    // 最適値を出す例なので、解けなかったときは終了理由を表示する。
    if (result.status != LP::Status::Optimal) {
        std::cout << result.status << '\n';  // 終了状態を名前で出力する
        return 0;
    }

    const auto& scaled = *result.feasible;  // xベクトルには元の時間ではなく変換後の量が入る
    const double inverse = scaled.x[t];  // 有限な時間上限と正の固定消費により理論上は正
    if (!(inverse > 0)) {
        std::cout << "cannot recover times\n";
        return 0;
    }
    std::cout << scaled.objective << '\n';  // 目的値はそのまま最良の効率
    // tで割って元の時間に戻す
    std::cout << scaled.x[u] / inverse << ' ' << scaled.x[v] / inverse << '\n';
}
```

**出力例**

```text
2.625
4 2
```


### 18　予備設備を開くかを外側で選び、各案の最善の配分を比べる

通常設備、予備設備、外注先で注文を分担する。予備設備には、開いた日だけ発生する固定費がある。「閉じる」「開く」の各案ではこの費用が定数になるので、案を外側で2通り試し、中のLPで連続的な配分を決める。例では閉じると費用20、開くと固定費を含めて16。予備設備を開き、通常2、予備2、外注1を選ぶ。

**入力形式**　`注文量 通常設備の上限 予備設備の上限 開設費`、次に `通常の単価 予備の単価 外注の単価`。すべて非負、外注量には上限がない。出力は採用案、総費用と3か所の配分。最適費用が同じなら閉じる案を選ぶ。

**入力例**

```text
5 2 2 4
1 2 6
```

**コード**

```cpp
#include "linear_program_v14.hpp"  // 連続量の線形計画を記述して解く
#include <array>
#include <iostream>
#include <optional>

using LP = linear_programming::LinearProgram;  // この例ではモデルの型をLPと呼ぶ

int main() {
    double demand, regular_cap, backup_cap, opening_fee;
    std::array<double, 3> unit_cost{};
    std::cin >> demand >> regular_cap >> backup_cap >> opening_fee;
    std::cin >> unit_cost[0] >> unit_cost[1] >> unit_cost[2];

    LP model(3);  // 0は通常、1は予備、2は外注の量。全て非負
    model.set_var_bounds(0, 0, regular_cap);  // 通常設備の処理上限
    model.add_eq(std::array{1, 1, 1}, demand);  // 3か所の合計で注文量を満たす
    model.minimize(unit_cost);  // 共通の変動費を設定する

    std::optional<LP::Solution> best;  // 2案のうち、安い方の解を値として保存
    bool best_open = false;
    for (bool open : {false, true}) {
        model.set_var_bounds(1, 0, open ? backup_cap : 0);  // 閉じた案では予備設備の量を0に固定
        model.set_objective_offset(open ? opening_fee : 0);  // 開いた案だけに固定費を加える
        const auto result = model.solve();  // この案を前提に、最も安い配分を求める
        // このモデルでは外注で全量を賄える。未確定なら比較を止める
        if (result.status != LP::Status::Optimal) {
            std::cout << result.status << '\n';  // 最適と確認できなかった理由
            return 0;
        }
        const auto& plan = *result.feasible;  // 固定費込みの候補
        if (!best || plan.objective < best->objective) {  // 同額なら先に調べた閉じる案を維持
            best = plan;  // 変数の配分も一緒にコピーして次の求解後まで残す
            best_open = open;
        }
    }
    std::cout << "backup " << (best_open ? "on" : "off") << '\n';
    std::cout << *best << '\n';  // 採用したSolutionの総費用と配分を表示
}
```

**出力例**

```text
backup on
{objective=16, x=[2, 2, 1]}
```

