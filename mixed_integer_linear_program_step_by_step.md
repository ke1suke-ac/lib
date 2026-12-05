# 混合整数線形計画（MILP）を配送計画で学ぶ

注文を一件引き受けるか、箱を何個積むか、余った場所にばら荷を何kg積むか。この三つを一緒に決めるとき、車の容量と売上の両方を考える必要がある。本ガイドでは、小さなトラック一台から始めて、最後には二台への注文の割り振りをコードにする。

C++の変数、配列、関数呼び出しを使ったことがあれば読み進められる。最初の四つの例でモデルの作り方を、発展⑩〜⑭で時間を区切った求解や局所探索の使い方を学ぶ。

使用するヘッダは本体と、その本体が読み込むLPの二つ。[mixed_integer_linear_program_v08.hpp](mixed_integer_linear_program_v08.hpp) ／ [linear_program_v14.hpp](linear_program_v14.hpp)

## 1. 何を解くライブラリか

### わかっている値と、これから決める値

車には荷物を積む場所が4枠ある。荷物Aには3枠が必要で、引き受けると利益が8入る。荷物Bには2枠が必要で、利益は5。どちらの荷物も一件ずつあり、分割して引き受けることはできない。必要な枠数や利益は、計画を立てる前からわかっている。以下では利益や費用を共通の金額単位で表す。

決めたいのは「Aを引き受けるか」「Bを引き受けるか」だ。そこで、引き受けたら1、見送ったら0という数を置く。A用の数を $a$、B用の数を $b$ と呼ぶ。積載に使う枠数は $3a+2b$ なので、守る条件は $3a+2b\le 4$。利益の合計は $8a+5b$ になる。**条件を守る案の中で、利益がいちばん大きい案を選ぶ**。これがこの例の問題である。

| Aを受ける $a$ | Bを受ける $b$ | 使用枠 | 利益 | 配送できるか |
|---:|---:|---:|---:|---|
| 0 | 0 | 0 | 0 | できる |
| 1 | 0 | 3 | 8 | できる |
| 0 | 1 | 2 | 5 | できる |
| 1 | 1 | 5 | 13 | 容量4を超える |

答えはAだけを運ぶ案で、利益は8。このように、決める値を**変数**、守る条件を**制約**、案の良し悪しを表す式を**目的関数**と呼ぶ。制約を全部守る案が**実行可能解**、その中で目的が最も良い案が**最適解**である。

### 一般の目的関数

$$z=c_ {0}+\sum_ {j=1}^{n}c_ {j}x_ {j}$$

| 記号 | 意味 |
|---|---|
| $n$ | 決めたい値の個数。最初の例では2 |
| $j$ | 数式の中で変数を順に指す番号。1から $n$ まで |
| $x_ {j}$ | $j$ 番目の決定。例では $x_ {1}=a$、$x_ {2}=b$ |
| $c_ {j}$ | その変数を1増やしたときに目的値がいくつ増えるか。例では8と5 |
| $c_ {0}$ | 全ての案に共通して加える定数。例では0。以降のコードでは `offset` と呼ぶ |
| $\sum$ | $j$ を順に変え、該当する項を全て足すという記号 |
| $z$ | その案の目的値。利益なら最大に、費用なら最小にする |

「荷物を受けるか」は **二値変数**で、値は0か1。「何箱か」は **整数変数**で、例えば0、1、2、3箱。「何kgか」は **連続変数**で、0.5kgや1.25kgも選べる。これらを一つのモデルに混ぜ、各変数に一定の係数を掛けた和で制約と目的を書くのが混合整数線形計画（Mixed-Integer Linear Programming、MILP）である。三種類を全部使う必要はない。

制約にも同じ足し算を使える。例えば「容量以下」「需要以上」「受注量とちょうど同じ」「2以上3以下」のいずれも書ける。二つの未知量どうしの積や、数量の二乗は、この形の式には直接入らない。配車したときだけ料金を払う、といった条件なら、二値変数と不等式に分けて表せる。発展⑥で実際に組み立てる。

## 2. 類似ソルバーと使い分け

同じ配送計画でも、何を固定できるかによって適した道具が変わる。最適値は問題の条件で決まる。専用の厳密解法を選ぶ利点は、その構造を使って、限られた時間でも最適解まで求めやすいことにある。

| 問題に残る特徴 | 選択肢 | どんなときに選ぶか |
|---|---|---|
| 全ての数量を小数にできる | 線形計画（LP） | 燃料や時間の配分など。全ての整数の選択がすでに決まっている場合も、残りの連続配分はLPで最適化できる。このときの最適値は、その固定案の下での値 |
| 各品物は一度だけ、容量は一種類、重さと容量は整数 | 0–1ナップサックの動的計画法 | 品物数を $n$、容量を $W$ として、$nW$ 程度の処理が予算に収まるとき。容量いっぱいまでの最適な組合せを厳密に求められる |
| 人と仕事を一対一で割り当てる。または、辺の容量・単価と各地点の流量収支で全条件を書ける | 割当法・最小費用流 | 整数の容量・需給量を持つ標準的なフローには整数の最適解がある（有限の最適値が存在する場合）。「車を出したら一律の配車料」のような条件が加わると、同じモデルでは表しにくい |
| 全てが整数で、順序や論理条件が多い | CP-SATなどの制約ソルバー | 作業時間の重なり禁止などを中心に表す場合の候補。CP-SATの制約に使う変数・係数は整数。量を整数単位にできるかを先に確認する |
| 箱数・採否・端数のある配分を一緒に選び、複数の予算や上下限も守りたい | 本ライブラリ | 一つの目的と複数の線形式でまとめて扱える。時間内に得た案を使う、決定の一部だけを解き直す、といった使い方もできる |

外部ソフトを導入できる環境なら、汎用MILPソルバーを比較対象にできる。例題や他の選択肢を調べる際の資料は以下にまとめた。[ナップサックの問題例（AtCoder）](https://atcoder.jp/contests/dp/tasks/dp_d) ／ [最小費用流（AtCoder Library）](https://atcoder.github.io/ac-library/production/document_ja/mincostflow.html) ／ [整数最適化（OR-Tools）](https://developers.google.com/optimization/mip) ／ [CP-SAT（OR-Tools）](https://developers.google.com/optimization/cp/cp_solver)

## 3. 最小コード ── 荷物を引き受けるか決める

二つのヘッダファイルと `main.cpp` を同じフォルダに置く。以下の各C++コードは**一つずつ** `main.cpp` にコピーして実行できる。入力値をコード内に書いているため、キーボード入力は不要。GCCのC++20モードを使う。

```sh
g++ -std=c++20 -O2 main.cpp -o example
./example
```

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int a = p.add_binary();  // 荷物Aを運ぶなら1
    const int b = p.add_binary();  // 荷物Bを運ぶなら1
    p.add_le({{a, 3}, {b, 2}}, 4);
    p.maximize({{a, 8}, {b, 5}});

    const auto r = p.solve();
    if (!r.feasible) {
        std::cerr << r << '\n';
        return 1;
    }
    const auto& s = *r.feasible;
    std::cout << s.x[a] << ' ' << s.x[b] << ' ' << s.objective << '\n';
}
```

出力は `1 0 8`。左から「Aを運ぶか」「Bを運ぶか」「利益」。冒頭の表と同じ答えを得た。

1. `using M = ...` はクラス名を短く呼ぶための別名。`M p;` で変数も制約もないモデルを作る。
2. `add_binary()` は引数を取らず、0か1を選べる変数を一つ追加する。返る `a` と `b` は**変数のID**。IDは種類にかかわらず追加した順に0、1、…と付く。`a` 自体は求解後もIDのままで、選ばれた値は `s.x[a]` から読む。
3. `{{a, 3}, {b, 2}}` は線形式の書き方。内側の組は `{変数ID, 係数}` で、`{a, 3}` が $3a$ を表す。`add_le(式, 4)` は式の値を4以下に制限する。`le` は「以下」（less than or equal）の略。
4. `maximize({{a, 8}, {b, 5}})` は、Aの利益8とBの利益5を採否に応じて足した合計を最大にする。第2引数の共通定数は省略すると0。
5. `p.solve()` がモデルを解く。引数を省略した場合、時間制限はない。返る `r` の `feasible` は解がある場合だけ値を持つため、先に有無を確かめる。`*r.feasible` が解そのもの。`x` がID順の値、`objective` が共通定数を含む目的値である。`std::cerr << r` では終了状態もまとめて読める。

## 4. 発展コード ── 一つずつ条件を足す

### 発展①　Bを複数箱運ぶ

最小コードから変わるのはBの作り方だけ。Bは在庫が3箱あり、1箱につき2枠を使い、利益5が入る。Aは依然として一件限りである。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int a = p.add_binary();  // 荷物Aを運ぶなら1
    const int b = p.add_integer(0, 3);  // Bの箱数は0、1、2、3
    p.add_le({{a, 3}, {b, 2}}, 4);
    p.maximize({{a, 8}, {b, 5}});

    const auto r = p.solve();
    if (!r.feasible) {
        std::cerr << r << '\n';
        return 1;
    }
    const auto& s = *r.feasible;
    std::cout << s.x[a] << ' ' << s.x[b] << ' ' << s.objective << '\n';
}
```

`add_integer(0, 3)` の0は最少箱数、3は最多箱数で、両端を含む。係数の2と5は**1箱あたり**なので変更しなくてよい。出力 `0 2 10` は、Bを2箱運ぶと4枠を使い切り、Aだけの利益8を上回ることを示す。整数変数で上下限を省略すると0以上、上限なしになる。実際の在庫がわかるときは上限に入れよう。

### 発展②　空いた枠にばら荷を積む

次に、好きな重さで引き受けられるばら荷を追加する。在庫は2kg、1kgにつき2枠を使い、利益は5。箱数と違い、0.5kgだけ運べる。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int a = p.add_binary();       // 荷物Aを引き受けるか
    const int b = p.add_integer(0, 3);  // 荷物Bを何箱引き受けるか
    const int v = p.add_var(0, 2);      // ばら荷を何kg引き受けるか
    p.add_le({{a, 3}, {b, 2}, {v, 2}}, 4);  // 車の容量は4枠
    p.maximize({{a, 8}, {b, 5}, {v, 5}});  // Aの単価、Bの箱単価、ばら荷のkg単価

    const auto r = p.solve();
    if (!r.feasible) {
        std::cerr << r << '\n';
        return 1;
    }
    const auto& s = *r.feasible;
    std::cout << s.x[a] << ' ' << s.x[b] << ' ' << s.x[v] << ' ' << s.objective << '\n';
}
```

`add_var(0, 2)` は0kgから2kgまでの連続変数を作る。`{v, 2}` の2は1kgが使う枠数、`{v, 5}` の5は1kgあたりの利益で、在庫上限の2とはそれぞれ役割が違う。

出力は `1 0 0.5 10.5`。Aを運ぶと1枠余り、ばら荷を0.5kg積める。利益は $8+5\times0.5=10.5$。ここで `v` を整数にすると、この案を表せなくなる。

### 発展③　ちょうど2箱を積む契約にする

発展②に「箱は合計2個」という条件を一行だけ足す。Aも一箱と数え、ばら荷は個数に含めない。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int a = p.add_binary();       // 荷物Aを引き受けるか
    const int b = p.add_integer(0, 3);  // 荷物Bを何箱引き受けるか
    const int v = p.add_var(0, 2);      // ばら荷を何kg引き受けるか
    p.add_le({{a, 3}, {b, 2}, {v, 2}}, 4);  // 車の容量は4枠
    p.add_sum({a, b}, 2, 2);  // 箱の個数をちょうど2にする
    p.maximize({{a, 8}, {b, 5}, {v, 5}});  // Aの単価、Bの箱単価、ばら荷のkg単価

    const auto r = p.solve();
    if (!r.feasible) {
        std::cerr << r << '\n';
        return 1;
    }
    const auto& s = *r.feasible;
    std::cout << s.x[a] << ' ' << s.x[b] << ' ' << s.x[v] << ' ' << s.objective << '\n';
}
```

`add_sum({a, b}, 2, 2)` は、列挙した変数を係数1で足し、下限2・上限2を課す。つまり $a+b=2$。同じIDを二度書くと二度足される。「最大2個」なら下限を0に、「少なくとも2個」なら上限を `M::inf` にする。ここで `M::inf` は正の無限大を表す。

出力は `0 2 0 10`。AとBを一箱ずつだと5枠必要なので、契約と容量の両方を守れるのはBを二箱積む案だけになる。

### 発展④　受注を満たす費用を最小にする

ここからは運送会社が注文を受けた後を考える。これまでは引き受けたい荷物を選べた。今度は**少なくとも2.5kg分の輸送能力を用意する**。自社手配は1kg箱単位で1箱の費用が1、外注は端数も選べて1kgあたり4。どちらも上限は3箱または3kgとする。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int k = p.add_integer(0, 3);  // 1箱で1kg
    const int h = p.add_var(0, 3);      // 不足分をkg単位で外注
    p.add_ge({{k, 1}, {h, 1}}, 2.5);
    p.minimize({{k, 1}, {h, 4}});

    const auto r = p.solve();
    if (!r.feasible) {
        std::cerr << r << '\n';
        return 1;
    }
    const auto& s = *r.feasible;
    std::cout << s.x[k] << ' ' << s.x[h] << ' ' << s.objective << '\n';
}
```

`k` は確保する箱数、`h` は外注するkg数。1箱が1kg分なので `{{k, 1}, {h, 1}}` の値が総輸送能力になる。`add_ge(式, 2.5)` はその下限を指定する。`minimize({{k, 1}, {h, 4}})` は箱単価1、外注単価4で費用を最小にする。

出力は `3 0 3`。2箱と外注0.5kgなら費用4、自社だけで3箱用意すれば費用3。契約は「少なくとも」なので余裕のある後者が選ばれる。

### 発展⑤　受注した量だけを運ぶ

今度は実際の荷物が2.5kgしかなく、ちょうどその量を届けたい。変えるのは `add_ge` の一か所である。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int k = p.add_integer(0, 3);
    const int h = p.add_var(0, 3);
    p.add_eq({{k, 1}, {h, 1}}, 2.5);  // ちょうど受注分だけ届ける
    p.minimize({{k, 1}, {h, 4}});

    const auto r = p.solve();
    if (!r.feasible) {
        std::cerr << r << '\n';
        return 1;
    }
    const auto& s = *r.feasible;
    std::cout << s.x[k] << ' ' << s.x[h] << ' ' << s.objective << '\n';
}
```

`add_eq(式, 2.5)` は左辺をちょうど2.5にする。3箱案は条件を外れ、出力は `2 0.5 4` になる。「必要な能力を確保」と「指定量を配送」の違いを、下限と等式で書き分けた。

### 発展⑥　自社便を出すときだけ配車料を払う

自社で1箱でも運ぶなら車が必要で、配車料2が掛かる。外注だけなら配車しなくてよい。さらに、どの案にも共通の事務費1が掛かる。前のモデルに、車を出すかを表す二値変数 `on` を加える。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int on = p.add_binary();      // 自社便を出すか
    const int k = p.add_integer(0, 3);  // 自社で運ぶ1kg箱の個数
    const int h = p.add_var(0, 3);      // 外注するkg数
    p.add_eq({{k, 1}, {h, 1}}, 2.5);  // 合計が受注量に一致
    p.add_le({{k, 1}, {on, -3}}, 0);  // 自社便を出さないと自社の箱は0
    p.minimize({{on, 2}, {k, 1}, {h, 4}}, 1);  // 配車料、箱単価、外注単価、共通費

    const auto r = p.solve();
    if (!r.feasible) {
        std::cerr << r << '\n';
        return 1;
    }
    const auto& s = *r.feasible;
    std::cout << s.x[on] << ' ' << s.x[k] << ' ' << s.x[h] << ' ' << s.objective << '\n';
}
```

箱数と配車を結び付ける式は $k\le 3 \mathrm{on}$。`on` が0なら箱数は0、`on` が1なら上限の3箱まで運べる。APIでは全ての変数を左辺に移し、`add_le({{k, 1}, {on, -3}}, 0)` と書く。1は箱数の係数、−3は配車変数の係数、最後の0は右辺。係数3には実際の最大箱数を使える。式の上では空の車も出せるが、正の配車料があるので最適案は不要な車を出さない。

目的は $2 \mathrm{on}+k+4h+1$。`minimize` の第2引数の1が全案に掛かる事務費で、配車したときだけ掛かる2は `on` の係数にする。出力 `1 2 0.5 7` は、配車料2、自社2箱分で2、外注0.5kgで2、事務費1の合計。全量外注なら11なので、自社便を出す価値がある。

### 発展⑦　納品量に幅を持たせ、係数を配列から渡す

発展⑥の受注量を「2.5kg以上、3kg以下」に緩める。モデルが大きくなると、係数をデータから組み立てて渡したくなる。ここで、同じ線形式を渡す二つの書き方も試す。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int on = p.add_binary();      // 自社便を出すか
    const int k = p.add_integer(0, 3);  // 自社で運ぶ1kg箱の個数
    const int h = p.add_var(0, 3);      // 外注するkg数
    const std::vector<M::Term> weight{{k, 1}, {h, 1}};
    p.add_row(weight, 2.5, 3);  // 合計の許容範囲は2.5〜3kg
    p.add_le({{k, 1}, {on, -3}}, 0);  // 自社便を出さないと自社の箱は0
    const std::array<double, 3> price{2, 1, 4};  // ID順に on, k, h
    p.minimize(price, 1);

    const auto r = p.solve();
    if (!r.feasible) {
        std::cerr << r << '\n';
        return 1;
    }
    const auto& s = *r.feasible;
    std::cout << s.x[on] << ' ' << s.x[k] << ' ' << s.x[h] << ' ' << s.objective << '\n';
}
```

`add_row(weight, 2.5, 3)` の後ろ二つは下限・上限で、両端を含む。`weight` は **疎形式**。`M::Term` 一つが `{ID, 係数}` で、式に現れる `k` と `h` だけを書く。省略したIDの係数は0、同じIDがあれば加算される。

一方、`price` は **密形式**。`on`、`k`、`h` のID順に、係数2、1、4を並べる。長さはその時点の全変数の個数と一致させ、使わない変数には0を入れる。`minimize(price, 1)` の1は引き続き事務費。疎形式と密形式はどちらも制約・目的の両方で使える。

出力は `1 3 0 6`。3kgの納品が許されたので、配車料2、自社3箱、事務費1となり、外注が不要になった。

### 発展⑧　翌便の受注量と運賃を変更する

発展⑥の「受注量と一致させる」モデルに戻る。朝の計画を解いた後、受注量、箱の運賃、事務費が順に変わったとする。制約を追加したときの戻り値を保存しておくと、対応する行を後から編集できる。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int on = p.add_binary();      // 自社便を出すか
    const int k = p.add_integer(0, 3);  // 自社で運ぶ1kg箱の個数
    const int h = p.add_var(0, 3);      // 外注するkg数
    const int delivery = p.add_eq({{k, 1}, {h, 1}}, 2.5);  // 合計が受注量に一致
    p.add_le({{k, 1}, {on, -3}}, 0);  // 自社便を出さないと自社の箱は0
    p.minimize({{on, 2}, {k, 1}, {h, 4}}, 1);  // 配車料、箱単価、外注単価、共通費

    auto print_cost = [&] {
        const auto r = p.solve();
        if (r.feasible) std::cout << r.feasible->objective << '\n';
        else std::cout << r.status << '\n';
    };
    print_cost();
    p.set_rhs(delivery, 3);             // 翌便の受注量は3kg
    print_cost();
    p.set_objective_coefficient(k, 4);  // 自社の箱単価が4に上昇
    print_cost();
    p.set_objective_offset(-1);         // 共通費1を、一律還付1に置き換える
    print_cost();
}
```

| 操作 | 引数が指すもの | 最小費用と理由 |
|---|---|---|
| 最初の `print_cost()` | 同じ `p` を解いて費用を一行出す、この例の補助関数 | 7。発展⑥と同じ |
| `set_rhs(delivery, 3)` | `delivery` は等式の行ID、3は新しい右辺のkg数 | 6。自社3箱、外注0kg |
| `set_objective_coefficient(k, 4)` | `k` は変数ID、4は新しい箱単価 | 13。箱と外注の単価が同じになり、配車料を節約できる全量外注が最安 |
| `set_objective_offset(-1)` | 目的定数を−1に置き換える | 11。費用12から還付1を引く。全案が等しく2安くなる |

行IDと変数IDはそれぞれ独立に0から付く。`set_rhs` は片側の制約または等式の右辺を更新する。整数を含むモデルで条件や目的係数が実際に変わると探索木は作り直し、以前の解は新条件で再検査される。条件を変えた直後に時間ゼロで読むと、再検査前で解が空の場合もある。目的定数だけの変更は案の順位を変えないので、探索を引き継げる。

### 発展⑨　上下限・行の係数・受付範囲を変更する

今度は発展②の積載計画を編集する。車を替えたため、積載量は2枠以上3枠以下になった。さらにAの梱包が大きくなり、最後にばら荷の受付を休止する。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int a = p.add_binary();       // 荷物Aを引き受けるか
    const int b = p.add_integer(0, 3);  // 荷物Bを何箱引き受けるか
    const int v = p.add_var(0, 2);      // ばら荷を何kg引き受けるか
    const int load = p.add_le({{a, 3}, {b, 2}, {v, 2}}, 4);  // 車の容量は4枠
    p.maximize({{a, 8}, {b, 5}, {v, 5}});  // Aの単価、Bの箱単価、ばら荷のkg単価

    auto print_profit = [&] {
        const auto r = p.solve();
        if (r.feasible) std::cout << r.feasible->objective << '\n';
        else std::cout << r.status << '\n';
    };
    p.set_row_bounds(load, 2, 3);                // 積載量は2枠以上3枠以下
    print_profit();
    p.set_row_terms(load, {{a, 4}, {b, 2}, {v, 2}});  // Aの所要枠が4に変わる
    print_profit();
    p.set_var_bounds(v, 0, 0);                   // ばら荷の受付を休止
    print_profit();
}
```

| 操作 | 変わる条件 | 最大利益 |
|---|---|---:|
| `set_row_bounds(load, 2, 3)` | `load` は積載行のID。下限2、上限3の両方を置き換える | 8 |
| `set_row_terms(load, ...)` | 同じ行の係数全体をAは4、Bとばら荷は2に置き換える。上下限は2と3を使い続ける | 7.5 |
| `set_var_bounds(v, 0, 0)` | 変数 `v` の上下限を両方0にして、ばら荷を受け付けない | 5 |

目的の全係数と向きを入れ替えるときは `maximize` または `minimize` をもう一度呼ぶ。目的の一項だけを編集する発展⑧との使い分けになる。毎ターン新しい条件が届く問題でも、IDを手元に残せばモデルの組み立てを繰り返さずに済む。

### 発展⑩　手元の案を登録し、結果と境界を読む

締切のある問題では、最初から一つ提出案を用意できると扱いやすい。発展⑥なら「全量を外注する」は必ず受注2.5kgを満たす。この案を登録して、まず探索時間ゼロで取り出し、その後に改善する。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int on = p.add_binary();      // 自社便を出すか
    const int k = p.add_integer(0, 3);  // 自社で運ぶ1kg箱の個数
    const int h = p.add_var(0, 3);      // 外注するkg数
    p.add_eq({{k, 1}, {h, 1}}, 2.5);  // 合計が受注量に一致
    p.add_le({{k, 1}, {on, -3}}, 0);  // 自社便を出さないと自社の箱は0
    p.minimize({{on, 2}, {k, 1}, {h, 4}}, 1);  // 配車料、箱単価、外注単価、共通費

    const std::array<double, 3> backup{0, 0, 2.5};  // 全量を外注する完成案
    if (!p.offer_solution(backup)) return 1;
    const auto current = p.solve({.time_limit_us = 0});  // ここでは探索を進めない
    std::cout << current << '\n';
    const auto final = p.solve({.want_bound = true});
    std::cout << final << '\n';
}
```

`offer_solution(backup)` の引数は**全変数の値をID順に並べた完成案**。ここでは `{配車0, 箱数0, 外注2.5}`。受理なら `true`、変数の個数・整数条件・制約などを満たさなければ `false`。受理は実行可能性の検査に通ったことを示し、現在の最良案を更新したかどうかにはかかわらない。整数・二値の成分には正確な整数値を入れる。

`time_limit_us = 0` は新しい探索を進めずに現在の結果を読む指定。`want_bound = true` は目的値の**境界**も依頼する。最小化の境界は「どんな案を作ってもこれより安くはならない」と確認できた下限、最大化なら「これより高くはならない」という上限である。

```text
{status=TimeLimit, objective_bound=none, feasible={objective=11, x=[0, 0, 2.5]}}
{status=Optimal, objective_bound=7, feasible={objective=7, x=[1, 2, 0.5]}}
```

最初の `TimeLimit` でも費用11の案は使える。二行目では、実際に出せる費用と費用の下限がともに7になった。仮に途中の費用が11、確認済み下限が7なら、さらに節約できる額は高々4である。境界を依頼しても確かめられなければ `objective_bound` は空になる。値0も有効な境界なので、`if (r.objective_bound)` で値の**有無**を確かめてから取り出す。

| `r.status` | 意味と、結果の使い方 |
|---|---|
| `Optimal` | ライブラリの数値精度で最適と判定。解を `feasible` から読む。独立に検証した境界は別項目 |
| `TimeLimit` | 今回の時間枠で終了。解があれば利用できる。未編集の同じモデルなら、もう一度 `solve` して続けられる |
| `Infeasible` | 全ての制約を同時に満たす案が存在しないと判定 |
| `Unbounded` | 実行可能な出発点があり、目的をいくらでも改善できると判定。有限の最適値はない |
| `NumericalFailure` | 数値計算上、結論を確定できなかった。`feasible` があれば候補として読める。可否や最適性はこの状態からは断定できない |

`Result`、`Solution`、`Status` はいずれも `cout` や `cerr` に渡せる。解の `x` は先頭20要素までを表示し、残りの個数を添える。プログラムからは `x` の全要素にアクセスできる。

### 発展⑪　短い時間枠で再開し、全体の締切も守る

発展⑩では最終的に時間無制限で解いた。今度は全体で約20msを使い、1回あたりの予算を約1msにする。小さな例は通常1回で解けるが、大きいモデルでも呼び出し方は同じである。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int on = p.add_binary();      // 自社便を出すか
    const int k = p.add_integer(0, 3);  // 自社で運ぶ1kg箱の個数
    const int h = p.add_var(0, 3);      // 外注するkg数
    p.add_eq({{k, 1}, {h, 1}}, 2.5);  // 合計が受注量に一致
    p.add_le({{k, 1}, {on, -3}}, 0);  // 自社便を出さないと自社の箱は0
    p.minimize({{on, 2}, {k, 1}, {h, 4}}, 1);  // 配車料、箱単価、外注単価、共通費

    const std::array<double, 3> backup{0, 0, 2.5};  // 全量を外注する完成案
    if (!p.offer_solution(backup)) return 1;
    const auto end = M::Clock::now() + std::chrono::milliseconds(20);
    M::Options slice;
    slice.time_limit_us = 1000;  // 1回につき最大約1ms
    slice.deadline = end;        // どの回も同じ締切を共有する
    slice.want_bound = true;
    auto r = p.solve({.time_limit_us = 0});  // 締切が早く来ても提出案がある
    while (r.status == M::Status::TimeLimit && M::Clock::now() < end) {
        r = p.solve(slice);
    }
    std::cout << r.status << '\n';
    if (r.feasible) std::cout << "cost " << r.feasible->objective << '\n';
    if (r.objective_bound) std::cout << "lower " << *r.objective_bound << '\n';
}
```

- `M::Clock` は経過時間を測る単調な時計。`now() + milliseconds(20)` で「今から20ms後」という**絶対締切**を一度だけ作る。
- `time_limit_us` は各呼び出しの開始から数える**相対時間**で、1000は1000マイクロ秒。既定値−1は相対制限なし、0は新しい探索を進めない指定。`deadline` の既定値は未指定、`want_bound` の既定値は `false`。両方の時間制限を指定すると早い方を使う。
- `TimeLimit` の間だけ、同じ `p` に次の短い時間枠を渡す。`deadline` をループの外で作ることで、呼び出すたびに全体の締切が先に延びるのを防ぐ。整数モデルでは中断した全体探索の続きから進む。
- 解けた場合の出力は `Optimal`、`cost 7`、`lower 7` の三行。締切が先に来た場合は得られた案を使う。時間制限は処理の区切りで確認するソフト締切なので、コンテストでは入出力などに必要な時間を手元に残す。

### 発展⑫　配車方針を固定して、残りの最小費用を比べる

「自社便を休むといくらか」「自社便を出して2箱運ぶならいくらか」を、元の受注モデルを保ちながら比べる。局所問題とは、元の選択肢の一部に条件を追加した問題を指す。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int on = p.add_binary();      // 自社便を出すか
    const int k = p.add_integer(0, 3);  // 自社で運ぶ1kg箱の個数
    const int h = p.add_var(0, 3);      // 外注するkg数
    p.add_eq({{k, 1}, {h, 1}}, 2.5);  // 合計が受注量に一致
    p.add_le({{k, 1}, {on, -3}}, 0);  // 自社便を出さないと自社の箱は0
    p.minimize({{on, 2}, {k, 1}, {h, 4}}, 1);  // 配車料、箱単価、外注単価、共通費

    const auto closed = p.solve_fixed({{on, 0}}, {.want_bound = true});
    const std::array<M::Fix, 2> plan{{{on, 1}, {k, 2}}};
    const auto two = p.solve_fixed(plan);
    const auto global = p.solve();
    for (const auto* r : {&closed, &two, &global}) {
        if (r->feasible) std::cout << r->feasible->objective << '\n';
        else std::cout << r->status << '\n';
    }
}
```

`solve_fixed({{on, 0}}, options)` の各組は `{整数または二値の変数ID, 固定する整数値}`。`on=0` とした局所問題では `k=0` となり、外注費10と事務費1の計11。`want_bound` を付けて得られる境界も**この固定条件の中だけ**に適用される。

`plan` の二つの `M::Fix` は `on=1` と `k=2`。全整数を決めても連続量 `h` は最適化され、費用7になる。最後の `p.solve()` では全選択肢が開かれていて費用7。出力は順に `11`、`7`、`7`。最初の局所解もその範囲では最適だが、費用11が元の問題の下限になるわけではない。

固定値はその変数の範囲に収まる整数とする。同じIDへの矛盾する二つの固定や範囲外の固定値は `Infeasible` となる。連続変数を一時的に特定値にしたいときは、必要に応じてモデルをコピーし、そのコピーで `set_var_bounds(j, v, v)` を使える。

### 発展⑬　現在の案から、指定した決定だけ選び直す

「自社便を出す」という決定を維持しつつ、箱数と外注量を再検討したい。固定するIDをたくさん挙げる代わりに、変更してよい整数変数だけを渡せる。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int on = p.add_binary();      // 自社便を出すか
    const int k = p.add_integer(0, 3);  // 自社で運ぶ1kg箱の個数
    const int h = p.add_var(0, 3);      // 外注するkg数
    p.add_eq({{k, 1}, {h, 1}}, 2.5);  // 合計が受注量に一致
    p.add_le({{k, 1}, {on, -3}}, 0);  // 自社便を出さないと自社の箱は0
    p.minimize({{on, 2}, {k, 1}, {h, 4}}, 1);  // 配車料、箱単価、外注単価、共通費

    const std::array<double, 3> center{1, 0, 2.5};  // 自社便は出すが全量を外注
    const auto same = p.solve_near(center, {});      // 自社便と箱数をどちらも固定
    const auto better = p.solve_near(center, {k});   // 自社便だけ固定、箱数を選び直す
    for (const auto* r : {&same, &better}) {
        if (r->feasible) std::cout << *r->feasible << '\n';
        else std::cout << r->status << '\n';
    }
}
```

`solve_near(center, free_ids)` の第1引数 `center` は、全変数の値をID順に並べた中心案。第2引数が自由にする整数IDの一覧である。`free_ids` に書いた整数・二値変数は選び直し、書かなかった整数・二値変数は中心の値に固定する。**連続変数は常に自由**で、中心の連続成分は読み取らない。自由な整数についても中心の値を使わない。

| 自由にする整数ID | 固定するもの | 自由に選べるもの | 実際の解 |
|---|---|---|---|
| `{}` | `on=1, k=0` | `h` | `{objective=13, x=[1, 0, 2.5]}` |
| `{k}` | `on=1` | `k, h` | `{objective=7, x=[1, 2, 0.5]}` |

「近く」とは**指定外の整数を動かさない**という意味。自由な箱数は0から2へも動ける。局所で得た解は元モデルでも検査され、良ければ元モデルの候補に入る。実際に範囲を狭めた局所探索の木は次回に持ち越さない。一方、固定によって元の範囲が変わらない場合は、そのまま全体探索を続ける。

### 発展⑭　自分の乱数で選び直す順番を変える

発展⑬を繰り返して、毎回違う決定を選び直す。ここで乱数に任せたいのは「次にどの決定を自由にするか」。新しい解が得られたら、それを次の中心に使う。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    const int on = p.add_binary();      // 自社便を出すか
    const int k = p.add_integer(0, 3);  // 自社で運ぶ1kg箱の個数
    const int h = p.add_var(0, 3);      // 外注するkg数
    p.add_eq({{k, 1}, {h, 1}}, 2.5);  // 合計が受注量に一致
    p.add_le({{k, 1}, {on, -3}}, 0);  // 自社便を出さないと自社の箱は0
    p.minimize({{on, 2}, {k, 1}, {h, 4}}, 1);  // 配車料、箱単価、外注単価、共通費

    const std::array<double, 3> start{1, 0, 2.5};
    if (!p.offer_solution(start)) return 1;
    std::array<int, 2> ids{on, k};
    std::mt19937 rng(42);
    std::shuffle(ids.begin(), ids.end(), rng);  // ここで外側の探索順を変える
    for (int free_id : ids) {
        const auto best = p.solve({.time_limit_us = 0});
        if (!best.feasible) return 1;
        p.solve_near(best.feasible->x, {free_id}, {}, rng);
    }
    const auto r = p.solve({.time_limit_us = 0}, rng);
    if (r.feasible) std::cout << r.feasible->objective << '\n';
}
```

`ids` に候補のIDを入れ、`mt19937 rng(42)` の42を乱数のシードにして `shuffle` する。各反復で最新の親の候補を読み、`{free_id}` の一変数だけを自由にする。`solve_near` の第3引数 `{}` は既定の `Options`、最後の引数が乱数生成器である。

`solve(options, rng)`、`solve_fixed(fixes, options, rng)`、`solve_near(center, ids, options, rng)` は、C++の `uniform_random_bit_generator` に適合する乱数生成器を参照で受け取る。この実装の求解手順は決定的で、これらのメソッドは乱数を消費しない。例で順番を変える操作は `shuffle` に集約されている。

出力は現在の候補の費用で、この実行例では `7`。箱数を先に選び直せば7に届く。一方、配車を先に見直して自社便を止めると、その後に箱数だけを動かしても11のままである。手を分けると行き詰まる場合には、発展⑬の `free_ids` に、連動して変えたい変数を一緒に入れられる。

### 発展⑮　連続量だけのケースと、解が返らない理由を見分ける

変数が全て連続なら、同じインターフェースでLPを解ける。二日間で合計1単位の増加が必要とする。今日の増減量は負でもよく、明日に回す量は0以上2以下。今日はできるだけ減らしたい。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p(2);  // ID 0は今日の増減量、ID 1は明日に回す量
    p.set_var_bounds(0, -M::inf, M::inf);
    p.set_var_bounds(1, 0, 2);
    p.add_eq(std::array{1., 1.}, 1);
    p.minimize(std::array{1., 0.});
    std::cout << p.solve() << '\n';

    p.set_var_bounds(0, 2, M::inf);       // 今日だけで2以上が必要になる
    std::cout << p.solve().status << '\n';
    p.set_var_bounds(0, -M::inf, M::inf); // 今日の下限を外す
    p.set_var_bounds(1, 0, M::inf);       // 明日の上限も外す
    std::cout << p.solve().status << '\n';
}
```

`M p(2)` は、0以上で上限のない連続変数を二つ作る。IDは0と1。`-M::inf` は下限なし、`M::inf` は上限なし。最初の `std::array{1., 1.}` は今日と明日を足す係数で、等式の右辺1が二日間の合計。目的の `std::array{1., 0.}` は今日の値だけを最小にする。

1. 明日を上限2にすると今日を−1にできる。最初の出力には `Optimal`、`objective=-1`、`x=[-1, 2]` が出る。
2. 今日を2以上、明日を0以上にすると合計は最小でも2になり、等式の右辺1を超える。二行目は `Infeasible`。
3. 今日の下限と明日の上限を外すと、明日に1積み増すたびに今日を1減らせる。合計を1に保ったまま今日をどこまでも減らせるので、三行目は `Unbounded`。

### 発展⑯　二台の車に注文を振り分ける

最後に、最小例の「一件を引き受けるか」を「**どの車で**引き受けるか」に拡張する。注文は三件で、重量は順に2、2、1、利益は7、6、4。車は二台で、容量は3と4、使った車だけに配車料2または3が掛かる。注文を分割せず、同じ注文は一度だけ運ぶ。利益から配車料を引いた残りを最大にしたい。

```cpp
#include "mixed_integer_linear_program_v08.hpp"

using M = mixed_integer_linear_programming::MixedIntegerLinearProgram;

int main() {
    M p;
    constexpr int vans = 2, orders = 3;
    const std::array<double, vans> capacity{3, 4}, fee{2, 3};
    const std::array<double, orders> weight{2, 2, 1}, gain{7, 6, 4};
    std::array<std::array<int, orders>, vans> take;
    std::vector<M::Term> profit;

    for (int t = 0; t < vans; ++t) {
        const int on = p.add_binary();         // 車tを使うなら1
        profit.push_back({on, -fee[t]});       // 配車料の分だけ利益を減らす
        std::vector<M::Term> load{{on, -capacity[t]}};
        for (int i = 0; i < orders; ++i) {
            const int id = p.add_binary();     // 車tで注文iを運ぶなら1
            take[t][i] = id;
            load.push_back({id, weight[i]});
            profit.push_back({id, gain[i]});
        }
        p.add_le(load, 0);                     // 総重量は配車した車の容量以下
    }
    for (int i = 0; i < orders; ++i) {
        p.add_sum({take[0][i], take[1][i]}, 0, 1);  // 同じ注文を二重に運ばない
    }
    p.maximize(profit);

    const auto r = p.solve();
    if (!r.feasible) {
        std::cerr << r << '\n';
        return 1;
    }
    const auto& s = *r.feasible;
    std::cout << s.objective << '\n';
}
```

`t` は車、`i` は注文の番号。`take[t][i]` には「車 `t` で注文 `i` を運ぶか」を表す二値変数の**ID**を保管する。`load` はまず `{on, -capacity[t]}` を持ち、各注文の `{id, weight[i]}` を足す。`add_le(load, 0)` は発展⑥の配車条件を車ごとに一行ずつ作る書き方である。`profit` には配車料を負、注文利益を正の係数で追加する。

車をまたぐ制約は別のループに書く。一つの注文について二台の `take` の合計を0以上1以下にするので、同じ注文から利益を二重に得ることはできない。出力 `12` は、二台で三件とも運んだときの $7+6+4-2-3$。どの注文をどの車に載せたかは、解の `s.x[take[t][i]]` で読める。

## 5. モデルを自分の問題に移すときの早見表

| やりたいこと | 使う型・メソッド | 例 |
|---|---|---|
| 選ぶ・個数を決める・小数の量を決める | `M`、`add_binary`、`add_integer`、`add_var` | 最小コード、発展①② |
| 上限・下限・一致・範囲を表す | `add_le`、`add_ge`、`add_eq`、`add_row`、`M::Term` | 最小コード、発展④⑤⑦ |
| 複数の選択肢の合計個数を制限する | `add_sum` | 発展③⑯ |
| 利益を最大化する・費用を最小化する・共通費を含める | `maximize`、`minimize`、第2引数 `offset` | 最小コード、発展④⑥ |
| 値が変わった条件を更新する | `set_rhs`、`set_row_bounds`、`set_row_terms`、`set_var_bounds`、`set_objective_coefficient`、`set_objective_offset` | 発展⑧⑨ |
| 解・終了理由・改善余地を読む | `solve`、`M::Result`、`M::Solution`、`M::Status`、`operator<<` | 最小コード、発展⑩⑮ |
| 初期案で始める・時間を分ける | `offer_solution`、`M::Options`、`M::Clock` | 発展⑩⑪ |
| いくつかの決定を固定・再検討する | `M::Fix`、`solve_fixed`、`solve_near`、各メソッドの乱数生成器付き呼び出し | 発展⑫〜⑭ |
| 最初から複数の連続変数を作る・端を無制限にする | `M(n)`、`M::inf` | 発展③⑮ |

**数の範囲。** `add_var()` も `add_integer()` も引数の既定値は `lo=0, hi=M::inf`。上下限は `lo <= hi` とし、有限の整数変数の端と明示する固定値は絶対値 $2^{53}$ 以下で扱う。一般整数では下限を切り上げ、上限を切り下げる。例えば0.2以上2.8以下なら1と2が残る。0.2以上0.8以下なら整数が一つもなく、結果は `Infeasible`。二値変数の範囲を変更しても選べる値は0と1の中に限られる。

**数値精度。** 係数と定数には有限値を使い、積や和が `double` の有限範囲に収まるよう単位を選ぶ。元の単位で、実数の境界と行の比較に用いる許容差は、検査する値を $v$ として $10^{-8}+10^{-10}\lvert v\rvert$。外部から与える整数成分は整数値そのものが必要である。証明用の境界の計算は既定の浮動小数点丸めを前提とするため、コンパイルに `-ffast-math` は付けない。

## 付録　ライブラリ実装

### A. 一回の `solve` の流れ

1. **変数の範囲と前回の状態を見る。** 全てが連続ならLPに渡す。整数の取り得る値が空の変数があれば実行不能。編集中に無効になった既存候補は、新しい条件で再検査する。
2. **提出できる候補を用意する。** 整数モデルの全体探索を始めるときは、各変数をその範囲内で0に最も近い値に置いた点を試す。元の制約を満たせば最初の候補になる。`offer_solution` で受け取った案も候補に使える。
3. **整数条件を一時的に緩めてLPを解く。** 例えば「0か1」を「0から1の間」として解く。元の全ての案が緩めた問題にも入るので、最大化なら緩めた問題は元の利益を上から押さえる手掛かりになる。必要に応じて、二値の競合から追加の制約を作って緩め過ぎを防ぐ。
4. **候補と境界を調べ、決まらなければ場合分けする。** 整数に丸めた案を元の条件で検査する。改善の可能性が残る範囲について整数変数を一つ選び、複数の範囲に分けて繰り返す。
5. **終了状態と候補を返す。** 解決済み、時間切れ、実行不能、非有界、数値上の未解決を区別する。締切で止まった全体探索は未処理の範囲と作業中のLPを保持する。結果を受け取る側が使うのは発展⑩の三項目である。

### B. LP緩和と、整数条件に戻す手順

最小コードでAとBの端数を許すと、Aを1件、Bを0.5件にできる。使用枠は $3+2\times0.5=4$、利益は $8+5\times0.5=10.5$。一件を半分だけ受けることはできないので、これは提出案にはならない。そこでBを0にする場合と1にする場合を調べる。Bが0なら最大利益8、Bが1なら残り2枠にAは入らず利益5。整数の最適値8が見えてくる。

一般の整数変数では、緩和解で最も近い整数からの距離が大きい変数を優先する。例えば値が2.7なら、最初に3に固定する枝、その後に2以下・4以上の枝を調べる。こうすれば3を試しつつ、他の整数値も取りこぼさない。根の緩和解で範囲の端に来た別の変数はその端を先に試し、端以外の枝も保存する。枝はスタックで管理し、戻るときに元の上下限を復元する。

### C. 各枝で解くLP

下位の `LinearProgram` は変数の上下限と、各行の左辺の上下限を扱う**上下限付き単体法**を使う。簡単にいえば、一部の値を上下限に置き、残りの値を制約から計算する。どの変数を制約から計算する役に置くかという組を**基底**と呼ぶ。改善に役立つ変数を選び、その役割を一つずつ交代させる操作が**ピボット**である。

入力の項は同じIDをまとめ、行は2のべき乗を利用して内部の大きさをそろえる。子の枝では多くの場合、変わったものは変数の上下限だけ。直前の基底を引き継ぎ、必要なら実行可能性を回復してから改善を続ける。全ての整数を明示的に固定する局所求解でも、元モデルを編集していなければ直前の局所LPの基底を次の固定案に利用できる。

### D. 見込みのない枝を省く根拠

最大化で、すでに利益8の実行可能な案を確認できたとする。ある枝のどの案も利益7以下だと確かめられれば、その枝は調べ終わりにできる。これが**分枝限定法**の「限定」に当たる。最小化では上下が逆で、確認済みの費用を下回り得ない枝を省ける。

実装は目的を内部で最大化向きにそろえ、既知の達成値と各枝の上界を比較する。LPで得た行の重みと、元の係数・上下限を使って境界を検算する。丸めるときは上界が小さくなり過ぎない向きに計算する。元の目的の定数は別に扱う。定数を除く目的が必ず整数になると確認できれば、例えば上界10.5を10に強められる。目的に連続量が寄与する発展②では、この切り下げは使えない。

解の候補にも二つの役割がある。元の単位の許容差内で実行可能なら利用者に返す候補になり得る。さらに保守的な検算を通った達成値だけを、他の枝を打ち切る根拠に用いる。これが、返却候補の目的値、`Optimal` の判定、任意の `objective_bound` を区別している理由である。

### E. 二値変数の競合、異常終了、計算規模

**競合する選択をまとめる。** 例えば三つの注文A、B、Cがどの二件を取っても同時に運べないとする。二件ずつの制約だけを連続に緩めると、三件とも0.5という案を許してしまう。「三件の合計は1以下」を足せば、その案を除ける。実装は二値の二項制約から互いに両立しない選択を集め、この形の条件をLP側に追加する。元の整数解の集合は保たれる。

**結論を確定できる場合を見分ける。** 実行不能と判断するには制約の矛盾を検査する。非有界の場合は、制約を守れる出発点と、そこから目的をいつまでも改善できる方向を確かめる。整数を含むときは、その方向に整数条件を保って進めることも必要になる。数値上の未解決な枝が残れば、全体を解決済みにせず `NumericalFailure` として区別する。

**規模を見積もる。** 変数数を $n$、行数を $m$ とすると、LPの主要な作業表はおおむね $mn$ に比例し、1回のピボットも $O(mn)$。疎形式でモデルを書いても、内部で使う主要な作業表は密な形で確保される。整数側では候補の組合せが増え、有限な箱数でも探索量は最悪で指数的に増える。大きい問題でどこまで進めたかは、時間だけでなく、発展⑩の「実行可能解があるか」「目的値と境界がどれほど離れているか」から読める。
