# 能動的クエリ選択｜ActiveQuerySelector ステップバイステップガイド

**4個の引き出しのどこかに荷物がある。質問を一つだけできるなら、何を聞くとよいだろうか。** このガイドでは、この小さな問題から出発して、センサーの誤り、質問費用、2問先の計画まで扱う。使用するのは C++20 のヘッダ `active_query_selector_v11.hpp`。各例には独立した `main` があり、順番に実行しなくても動く。

## 1. 何を解くライブラリか

### 選ぶのは次の質問

引き出しに左から 0、1、2、3 と番号を振る。「荷物が2番に入っている」という世界の候補を**仮説**と呼ぶ。最初は4通りとも同じくらいありそうだとする。

質問「荷物の番号は2以上か？」の答えが「はい」なら、候補は2番と3番に絞られる。「いいえ」でも0番と1番に絞られる。一方、「番号は3以上か？」では、「はい」なら場所が確定するが、「いいえ」なら3候補が残る。聞く前には答えが分からないので、**答えごとの改善を、その答えが出る確率で重み付けした平均**で比べる。

呼び出し側が用意するのは、仮説の重み、いま聞ける質問、各仮説での回答の予測である。ライブラリが返すのは質問列における最良候補の位置と、その質問の価値。実際に質問を送ること、答えを受け取ること、最後にどの引き出しと答えるかを決めることは呼び出し側が行う。

### 目的関数を読む

記号を次のように決める。

| 記号 | 意味 | 引き出しの例 |
|---|---|---|
| $N, h$ | 仮説の個数と番号。 $h$ は0から $N-1$ | $N=4$、 $h=3$ は3番に荷物がある世界 |
| $w(h), w$ | 現在、仮説 $h$ が正しいと考える確率と、その全体の分布。総和は1 | 初期値は各 $1/4$ |
| $\mathcal{Q}, q$ | 今聞ける質問の集合と、その中の1問。実際のAPIには順序付きの列を渡す | 境界1、2、3から一つ選ぶ |
| $K, y$ | 回答の種類数と、0から $K-1$ の回答番号 | $K=2$、いいえは0、はいは1 |
| $p(y\mid h,q)$ | 仮説 $h$ が正しいとき、質問 $q$ に $y$ が返る確率 | 正確なセンサーでは0か1 |
| $s(q,y)$ | 聞く前に予測した、質問 $q$ に $y$ が返る確率 | 境界2で「はい」の確率は $1/2$ |
| $w^{q,y}$ | 質問 $q$ に回答 $y$ を得た後の仮説分布 | 境界2で「はい」なら $(0,0,1/2,1/2)$ |
| $R(w)$ | 分布 $w$ のもとで、現在どれだけ不確かか、または最善を尽くしても平均でいくら損するか。小さいほどよい | 場所の不確かさ、当て損なう確率、配送ミスによる費用など |
| $c(q)$ | 質問 $q$ をする費用。意思決定のAPIで指定でき、省略時は0。他の目的でも0として読む | 追加の検査費用 |

回答に対する予測と、実際に回答が来た後の更新は、次の2式でつながる。

$$s(q,y)=\sum_ {h=0}^{N-1}w(h)\cdot p(y\mid h,q)$$

$$w^{q,y}(h)=\frac{w(h)\cdot p(y\mid h,q)}{s(q,y)}\qquad(s(q,y)>0)$$

たとえば初めは同じ重みの仮説AとBがあり、「はい」の確率がAで0.8、Bで0.4なら、「はい」を聞いた後の重みはA対Bで2対1になる。2式目の分母で割ると、この比を保ったまま全仮説の合計が1になる。

1問の生の改善量を $G(q)$、費用を引いたスコアを $S(q)$ と書く。選びたい質問 $q^{\ast}$ は、以下のスコアが最大になるもの。

$$G(q)=R(w)-\sum_ {y=0}^{K-1}s(q,y)\cdot R(w^{q,y})$$

$$S(q)=G(q)-c(q),\qquad S(q^{\ast})=\max_ {q\in\mathcal{Q}} S(q)$$

和は起こり得る回答だけを足す。式の左の $R(w)$ が「聞く前」、和の部分が「聞いた後の平均」で、その差が質問の価値である。APIの `gain` が $G$、`score` が $S$ に対応する。数式の記号とC++の変数名を同じにする必要はない。

| 欲しいもの | $R(w)$ の選び方 | 質問を選ぶAPI |
|---|---|---|
| 引き出し番号そのものについて情報を得たい | 仮説のばらつきを表す情報量（エントロピー、単位はビット） | `select`、候補が多数なら `select_screened` |
| どの配送区分なのかを知りたい | 区分の確率分布のエントロピー | `select_for_target` |
| 配送区分を1個だけ答えて当てたい | 最も有力な区分を答えたときの誤答確率 | `select_for_accuracy` |
| 所要時間を予測したい | 最善の予測値からの誤差を二乗した平均 | `select_for_squared_error` |
| 配送ミスや検査による費用を減らしたい | 選べる最終行動のうち、平均損失の最小値 | `select_for_decision` |

ビットの目安は、公平な「はい／いいえ」が解決する不確かさが1ビット。常に同じ答えを返す質問の情報利得は0ビットになる。`select_for_accuracy_plan` だけは複数問を扱う。上の「聞いた後」を「指定した問数を聞き終えた後」に置き換え、途中の答えに合わせて次の質問を選べる条件で、最終的なラベル正答率の改善を最大化する。

## 2. 類似ソルバーと使い分け

| 問題の条件 | 選択肢 | 判断の目安 |
|---|---|---|
| 場所が順序付きで、任意の境界について誤りなく質問できる。目標は最悪の質問回数を最小にして必ず特定すること | 二分探索 | $N$ 候補には最悪 $\lceil\log_ {2}N\rceil$ 問で足りる。 $d$ 回の二択で区別できるのは最大 $2^d$ 通りなので、これが最適。ここで $d$ は質問回数 |
| 仮説の確率が既知、各質問は同じ費用、誤りなし。「任意の部分集合に入っているか」を聞けて、一意に識別するまでの平均質問数を最小にしたい | ハフマン木 | 各葉が仮説、葉の深さがその仮説を当てるまでの問数になる。平均の深さを最小にできる。使用可能な質問が3個のセンサーに限定される場合は、木の分岐を実際に聞けるか確認する |
| 質問候補も仮説も列挙でき、1問の期待利得が目的 | このライブラリの全候補評価 | 時間切れがなく、指定したモデルが正しい範囲では、各候補の目的値を計算して最良を選ぶ。同じ1問・同じ目的なら、別の厳密法に替えても数学的な最適値は同じ |
| 観測を受け続けて状態を推定したい。位置が移動し、候補の生成や入れ替えも必要 | 粒子フィルタ | ありそうな状態を標本（粒子）として持ち、それらを動かして推定を更新する。ある時点の粒子・重みと観測モデルを用意できれば、次にどこを測るかをこのライブラリで選ぶ組み合わせもできる |
| 行動によって世界が変わる、次に合法な行動が変わる、途中の報酬も重要 | 部分観測の逐次計画、モンテカルロ計画 | 状態遷移・報酬・観測を扱う計画器が候補。静止した世界について、残った質問がどの分岐でも使え、少数問後の正答率が目的なら本ガイドの先読みを使える |

「1問で最大の情報」と「正体が判明するまでの最少質問数」は異なる目的である。たとえば、最後に1回当てる競技なら、1ビットを得たことより、正答率が何ポイント上がったかが直接の評価になる。ハフマン木と状態遷移を伴う計画の背景は、次の資料で読める。[Princeton『Algorithms』のハフマン符号](https://algs4.cs.princeton.edu/lectures/keynote/55DataCompression-2x2.pdf)・[Poole & Mackworth の部分観測意思決定過程](https://www.artint.info/3e/html/ArtInt3e.Ch12.S5.html)

## 3. 最小コード｜4個の引き出しに1問だけ聞く

[active_query_selector_v11.hpp](./active_query_selector_v11.hpp) と、以下のどれか一つを保存した `example.cpp` を同じフォルダに置く。各コードブロックには必要な宣言と `main` がすべて含まれる。GCC 12.2 での実行方法は全例共通。

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion example.cpp -o example
./example
```

最初は仮説を4個、回答を2種類に固定する。質問の値 `cut` が2なら「荷物の番号は2以上か？」という意味である。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    ActiveQuerySelector selector(4, 2, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    const auto result = selector.select(queries);
    std::cout << "cut=" << queries[result.best->index] << '\n';
    std::cout << result << '\n';
}
```

実行結果（GCC 12.2）

```text
cut=2
best={index=1, gain=1, score=1}, evaluated=3, timed_out=false
```

1. `predict(h, cut)` の第1引数 `h` は「仮にそこに入っていたら」という仮説番号。第2引数 `cut` は候補列から取り出した実際の質問値。`h >= cut` は `bool` を返すため、整数の確定回答として解釈され、偽が回答0、真が回答1になる。
2. `selector(4, 2, predict)` の `4` は仮説数、`2` は回答の種類数、`predict` は先ほどの関数。仮説数を渡すコンストラクタは全仮説を等確率にする。`std::size_t` はここで非負の番号を表す整数型である。
3. `queries{1, 2, 3}` は使える境界を並べたもの。`select(queries)` の引数はこれだけで、仮説全体の情報利得を比べる。時間制限は省略している。
4. `result.best` は候補があるときだけ値を持つ `std::optional<Choice>`。この例は候補が非空で時間制限もないので、そのまま `->index` を読める。`index=1` は**列の0始まりの位置**。実際の質問値は `queries[1]`、つまり2である。
5. `gain=1` は1ビットの情報を得るという意味。境界2は2対2、境界1と3は1対3の分割になる。`evaluated=3` は3候補の評価が完了したことを示す。`timed_out=false` で時間切れはなく、費用を使わないので `score` は `gain` と同じ。結果自体を `std::cout` または `std::cerr` に渡すと、これらが1行にまとまる。

以降の例は、観測の扱い → 採点目的の選び方 → 複数問・多数候補・時間管理の順に進む。

## 4. 観測を受けて、次の質問につなぐ

### 発展①｜答えを反映し、もう一度聞く

**最小例からの変更**は、選択の後に `observe` を呼び、使った候補を取り除くこと。荷物を3番に置いて2回試す。仮説の採点に使う `predict` と、現実から返ってきた `answer` は別々に扱う。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    ActiveQuerySelector selector(4, 2, predict);

    std::vector<std::size_t> queries{1, 2, 3};
    const std::size_t actual_drawer = 3;  // 実演用。選択器には渡さない。

    for (int turn = 0; turn < 2; ++turn) {
        const auto result = selector.select(queries);
        if (!result.best) break;
        const auto i = result.best->index;
        const auto cut = queries[i];
        const std::size_t answer = actual_drawer >= cut;  // 実機ならここで尋ねる。
        if (!selector.observe(cut, answer)) return 1;

        std::cout << "cut=" << cut << ", answer=" << answer << ", weights=";
        for (double w : selector.weights()) std::cout << ' ' << w;
        std::cout << '\n';

        queries.erase(queries.begin() + static_cast<std::ptrdiff_t>(i));
    }
}
```

実行結果（GCC 12.2）

```text
cut=2, answer=1, weights= 0 0 0.5 0.5
cut=3, answer=1, weights= 0 0 0 1
```

1. `actual_drawer=3` は回答装置の代役にだけ使う。`result.best` を確認してから選んだ質問値 `cut` を取り出す。`answer` はその質問に対する実回答の番号である。
2. `observe(cut, answer)` の第1引数には、実際に聞いた質問値を渡す。たとえば初回は `observe(2, 1)`。0番・1番ではこの答えが起こらず、2番・3番に半分ずつの重みが残る。全仮説と矛盾する回答なら `false` が返り、それまでの分布を保つ。この実演では矛盾した時点で終了する。
3. `weights()` は元の仮説順の正規化済み重みを `std::span<const double>` で返す。ビューを使うのは次の更新・`reset` までとし、履歴が必要なら値をコピーしておく。
4. `erase` は質問を1回しか使えないという**この例のルール**。`select` 自体は重みや候補列を変更しない。2問目の列は `{1, 3}` なので、位置1から取得する質問は今度は3になる。

### 発展②｜最初から有力な仮説がある

**最小例からの変更**は、コンストラクタの第1引数を仮説数から重みの列に替えること。荷物が0番に置かれることが多いと分かっている場面を考える。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    const std::array prior{4.0, 2.0, 1.0, 1.0};
    ActiveQuerySelector selector(prior, 2, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    const auto first = selector.select(queries);
    std::cout << "weighted cut=" << queries[first.best->index] << '\n';

    selector.reset(std::array{1.0, 1.0, 1.0, 1.0});
    const auto next = selector.select(queries);
    std::cout << "reset cut=" << queries[next.best->index] << '\n';
}
```

実行結果（GCC 12.2）

```text
weighted cut=1
reset cut=2
```

`prior{4, 2, 1, 1}` は、番号順の「ありそうな度合い」。合計8なので、確率は $4/8, 2/8, 1/8, 1/8$ になる。境界1なら0番の確率が半分、残りの合計も半分。この場合は個数を1対3に分けた方が、質問の回答を確率で半分ずつに分けられる。

`selector(prior, 2, predict)` の `2` は引き続き回答の種類数。仮説数は `prior.size()` から決まる。重みは有限・非負、配列は非空で、少なくとも一つは正とする。0は最初から除外してよい仮説を表す。`reset(new_weights)` は新しい事前分布でやり直すときに使う。仮説数も変更できる。その場合、モデル・ラベル表なども新しい仮説番号に対応するようにしておく。

### 発展③｜たまに外れる二値センサー

**最小例からの変更**は `predict` の戻り値。10回に1回は逆を答えるセンサーでは、同じ場所でも回答が揺れる。「はい」が出る確率を返し、回答後の重みも観察する。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut ? 0.9 : 0.1;
    };
    ActiveQuerySelector selector(4, 2, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    const auto result = selector.select(queries);
    const auto cut = queries[result.best->index];
    std::cout << "cut=" << cut << ", gain=" << result.best->gain << '\n';
    if (!selector.observe(cut, 1)) return 1;
    for (double w : selector.weights()) std::cout << w << ' ';
    std::cout << '\n';
}
```

実行結果（GCC 12.2）

```text
cut=2, gain=0.531004
0.05 0.05 0.45 0.45
```

`double` を返すモデルは `K=2` 専用で、その値が**回答1の確率**になる。実際に条件を満たすときは `0.9`、満たさないときでも誤って「はい」を返す確率が `0.1`。ライブラリは回答0の確率を1から引いて求める。ここで乱数を引いて回答を一つ返すと、それは別のモデルになる。

境界2で「はい」が出た後、2番の重みは $(1/4)\times 0.9 \div 0.5=0.45$。0番の重みも0.05残る。正確なセンサーと同じ質問を選んでいても、利得は1ビットから約0.531ビットに下がる。誤答の可能性があると、答えを受け取った後も不確かさが残るためである。

### 発展④｜「左・同じ・右」の3種類を報告する

**発展③からの変更**は、回答数を3にして、各回答の確率を並べて返すこと。今度は `cut` をセンサーを置く位置と読み、荷物がその左か、同じ位置か、右かを測る。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        std::array<double, 3> p{0.1, 0.1, 0.1};
        const std::size_t correct = h < cut ? 0u : (h == cut ? 1u : 2u);
        p[correct] = 0.8;
        return p;
    };
    ActiveQuerySelector selector(4, 3, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    const auto result = selector.select(queries);
    const auto cut = queries[result.best->index];
    std::cout << "cut=" << cut << '\n';
    if (!selector.observe(cut, 1)) return 1;  // 「同じ位置」と報告された。
    for (double w : selector.weights()) std::cout << w << ' ';
    std::cout << '\n';
}
```

実行結果（GCC 12.2）

```text
cut=1
0.0909091 0.727273 0.0909091 0.0909091
```

番号0は「左」、1は「同じ」、2は「右」。`predict` は長さ3の `p` を作り、正しい位置関係の確率を0.8、他の二つを各0.1にする。たとえば `h=0, cut=1` なら `{0.8, 0.1, 0.1}`。各値は0以上1以下で、合計は1になる。`observe(cut, 1)` の `1` は受け取った回答番号で、ここでは「同じ」を意味する。

最初に選ばれた `cut=1` に対してこの回答が来ると、1番の重みは他のそれぞれの8倍になる。出力の約0.727273は $8/11$ である。予測表を事前に作る場合は、`std::array` の参照や `std::span<const double>` など、回答番号で読める長さ $K$ の確率列も使える。

### 発展⑤｜整数の測定値を回答番号にまとめる

**発展④からの変更**は、3個の確率を作る方法。センサーが符号付きの整数を返すとしよう。真の距離 `h - cut` に、測定誤差 −1、0、+1 がそれぞれ確率0.25、0.5、0.25で加わる。符号だけを回答に残したい。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>

int main() {
    const std::array edges{-5, 0, 1, 6};
    auto predict = [&](std::size_t h, std::size_t cut) {
        const int distance = static_cast<int>(h) - static_cast<int>(cut);
        auto log_mass = [distance](int lo, int hi) {
            const std::array noise_prob{0.25, 0.50, 0.25};
            double mass = 0;
            for (int noise = -1; noise <= 1; ++noise) {
                const int reading = distance + noise;
                if (lo <= reading && reading <= hi)
                    mass += noise_prob[static_cast<std::size_t>(noise + 1)];
            }
            return mass > 0 ? std::log(mass) : -std::numeric_limits<double>::infinity();
        };
        return active_query::integer_bands(edges, log_mass);
    };
    ActiveQuerySelector selector(4, 3, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    const auto p = predict(2, 2);
    std::cout << "p=" << p[0] << ' ' << p[1] << ' ' << p[2] << '\n';
    std::cout << selector.select(queries) << '\n';
}
```

実行結果（GCC 12.2）

```text
p=0.25 0.5 0.25
best={index=0, gain=0.719361, score=0.719361}, evaluated=3, timed_out=false
```

- `edges{-5, 0, 1, 6}` は**昇順で重複のない境界**。隣り合う2個から1区間を作るので回答数は3になる。区間は順に `[-5, 0)`、`[0, 1)`、`[1, 6)`。この例の全測定値を含む。
- `log_mass(lo, hi)` は、**両端を含む**整数区間の確率の自然対数を返す関数。たとえば最初の呼び出しの引数は −5 と −1。各 `reading` がその範囲にあれば対応する確率を足す。`noise + 1` は誤差 −1、0、+1 を配列の添字0、1、2に移す。
- `active_query::integer_bands(edges, log_mass)` は対数を通常の確率に戻した `std::array<double, 3>` を返す。確率0の区間には負の無限大を返す。この関数は帯の外に落ちた確率を再配分しない。実際の観測モデルでも、帯全体で確率が1になるよう境界や端の扱いを決める。
- `predict(2, 2)` の真の距離は0。符号はそのまま誤差の符号になり、左・同じ・右の順に出力が `0.25 0.5 0.25` になる。ここを単独で点検してから `select` に渡すと、境界の1ずれを見つけやすい。

### 発展⑥｜質問列にない観測で重みを更新する

**発展③からの変更**は、記録済みの別センサーの通知を取り込むこと。ここでは「右側を示す通知が来た」という事実がすでにある。その通知は、荷物が右側なら0.8、左側なら0.2の確率で発生する。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    ActiveQuerySelector selector(4, 2, predict);

    const bool updated = selector.observe_log_likelihood([](std::size_t h) {
        return std::log(h >= 2 ? 0.8 : 0.2);
    });
    std::cout << std::boolalpha << "updated=" << updated << '\n';

    const bool impossible = selector.observe_log_likelihood([](std::size_t) {
        return -std::numeric_limits<double>::infinity();
    });
    std::cout << "accepted impossible=" << impossible << '\n';
    for (double w : selector.weights()) std::cout << w << ' ';
    std::cout << '\n';
}
```

実行結果（GCC 12.2）

```text
updated=true
accepted impossible=false
0.1 0.1 0.4 0.4
```

`observe_log_likelihood(log_like)` の引数は、仮説番号 `h` から**今回実際に起きた観測の自然対数尤度**を返す関数。尤度とは「その仮説の世界で今回の観測がどれだけ起きやすいか」で、更新後の仮説の確率とは役割が違う。初期確率が等しい今回は、0.2、0.2、0.8、0.8を合計2で割って表示の重みになる。

`std::log` は自然対数。情報利得の単位をビットにする底2の対数とは使い分ける。有限の対数尤度、または不可能を表す負の無限大を返せる。仮説間で合計が1になるように尤度を作る必要はない。全仮説に共通の定数を対数尤度に足しても、正規化後の比率は同じ。二度目の呼び出しでは全ての観測確率を0にしたため `false` になり、最初の更新結果が残る。`observe(q, y)` で取り込んだ同じ証拠をこの方法でも入れると二重計上になる。

## 5. 知りたいことに合わせて質問を変える

### 発展⑦｜引き出しが違っても配送区分が同じならまとめる

**発展②からの変更**は、関心の対象を仮説番号から整数の**ラベル**にすること。次の配送センターで必要なのはどの引き出しを開けるかよりも、どの配送区分を準備するかだとする。

| 引き出し $h$ | 0 | 1 | 2 | 3 |
|---|---:|---:|---:|---:|
| 今回の重み | 1 | 4 | 3 | 2 |
| 配送区分 `labels[h]` | 0 | 1 | 0 | 2 |

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    const std::array prior{1.0, 4.0, 3.0, 2.0};
    ActiveQuerySelector selector(prior, 2, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    const std::array labels{0, 1, 0, 2};
    auto label = [&](std::size_t h) { return labels[h]; };

    const auto result = selector.select_for_target(queries, label);
    std::cout << "cut=" << queries[result.best->index] << ", bits=" << result.best->gain << '\n';
}
```

実行結果（GCC 12.2）

```text
cut=3, bits=0.721928
```

`select_for_target(queries, label)` の第1引数はこれまでと同じ質問列。第2引数の `label(h)` が区分の整数IDを返す。同じIDの仮説の重みを合計すると、区分0・1・2の確率は0.4、0.4、0.2になる。IDは連番でなくても、負でもよい。

境界3は「区分2か、それ以外か」を誤りなく分ける。境界2を聞くと、区分0が境界の両側に存在する。境界3で「はい」になる確率は0.2で、この枝の区分は確定。「いいえ」の確率は0.8で、この枝には重み4対4の2区分が残り、不確かさは1ビットになる。質問前の約1.522ビット（付録Bの式）から質問後の平均 $0.2\times 0+0.8\times 1=0.8$ ビットを引くと、出力の約0.722ビットが得られる。

### 発展⑧｜最後に配送区分を一つ答えて、当たる確率を上げる

**発展⑦から変えるのは評価メソッドだけ**。重みもラベルも予測も同じまま、「1区分だけ答えたときの正答率」に目標を切り替える。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    const std::array prior{1.0, 4.0, 3.0, 2.0};
    ActiveQuerySelector selector(prior, 2, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    const std::array labels{0, 1, 0, 2};
    auto label = [&](std::size_t h) { return labels[h]; };

    const auto result = selector.select_for_accuracy(queries, label);
    std::cout << "cut=" << queries[result.best->index] << ", gain=" << result.best->gain << '\n';
}
```

実行結果（GCC 12.2）

```text
cut=2, gain=0.3
```

`select_for_accuracy(queries, label)` の引数は発展⑦と同じ。ここでの `gain` は正答率の**増分**で、0.3なら30パーセントポイント上がる。もとの正答率は、最多区分を選ぶので0.4。以下は各回答で最多の区分を選ぶと当たる重みを、10個分の重みで数えたもの。

| 質問 | 「いいえ」で当たる重み | 「はい」で当たる重み | 質問後の平均正答率 | 正答率の改善 | 発展⑦の情報利得 |
|---|---:|---:|---:|---:|---:|
| 境界1 | 1 | 4 | 0.5 | 0.1 | 0.144ビット |
| 境界2 | 4 | 3 | 0.7 | **0.3** | 0.675ビット |
| 境界3 | 4 | 2 | 0.6 | 0.2 | **0.722ビット** |

たとえば境界2の「いいえ」は引き出し0・1。区分1と答えると重み4が当たる。「はい」は引き出し2・3で、区分0と答えると重み3が当たる。合わせて $7/10$ なので境界2が選ばれる。どの区分を提出するかが必要なら、実回答で `observe` した後、`weights()` を区分別に合計して最大の区分を提出する。

### 発展⑨｜数値の予測誤差を小さくする

**発展⑧からの変更**は、区分番号に代えて、仮説ごとの所要時間を渡すこと。計算を追いやすいよう事前分布は最小例の等確率に戻す。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    ActiveQuerySelector selector(4, 2, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    const std::array minutes{10.0, 11.0, 12.0, 20.0};
    auto value = [&](std::size_t h) { return minutes[h]; };
    const auto result = selector.select_for_squared_error(queries, value);
    std::cout << "cut=" << queries[result.best->index] << ", gain=" << result.best->gain << '\n';
}
```

実行結果（GCC 12.2）

```text
cut=3, gain=15.1875
```

`select_for_squared_error(queries, value)` の `value(h)` は有限な実数。`minutes` は引き出し0から順に10分、11分、12分、20分を返す。二乗誤差を小さくする予測値は、現在の重みを使った所要時間の平均である。

質問前の予測は13.25分、二乗誤差の平均は15.6875分²。境界3で「はい」なら20分で確定し、「いいえ」なら10、11、12分の平均11分を答える。質問後の平均二乗誤差は0.5分²、差は出力どおり15.1875分²。`gain` は分²の改善量で、実際の所要時間の予測値は、観測後の重みと `minutes` の加重平均で求める。

### 発展⑩｜最終行動の選び間違いに異なる損失を付ける

**発展⑧の正解・不正解を、行動ごとの損失に拡張**する。荷物は同じ4個の引き出しにあり、作業員を左と右のどちらに送るかを決める。左側は引き出し0・1、右側は2・3である。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    ActiveQuerySelector selector(4, 2, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    const std::array<bool, 2> send_right{false, true};
    auto loss = [](bool right, std::size_t h) {
        const bool parcel_is_right = h >= 2;
        if (right == parcel_is_right) return 0.0;
        return right ? 1.0 : 4.0;
    };

    const auto result = selector.select_for_decision(queries, send_right, loss);
    std::cout << "cut=" << queries[result.best->index] << ", gain=" << result.best->gain << '\n';
}
```

実行結果（GCC 12.2）

```text
cut=2, gain=0.5
```

`select_for_decision(queries, send_right, loss)` では、質問列に加えて**最終行動の列**と**損失関数**を渡す。`send_right` の `false` は左へ送る、`true` は右へ送る行動。`loss(right, h)` の第1引数は行動の**値**、第2引数は真の仮説番号。正しく送れば0、不要なのに右へ送れば1、右に送るべきときに左へ送れば4の損失とした。質問があるときは最終行動を少なくとも一つ用意する。

質問前に左へ送る場合の期待損失は $4\times 1/2=2$、右へ送る場合は $1\times 1/2=0.5$。現時点の最善は一律に右へ送ること。境界2を聞けば正しい側へ送れるので損失は0になり、質問の価値は0.5になる。戻り値の `index` は質問列の位置を指す。実際に作業員を送る段階では、観測後の重みで各行動の期待損失を計算し、最小の行動を選ぶ。

### 発展⑪｜質問費用を引き、聞かずに済ませる判断も加える

**発展⑩からの変更**は、境界2の検査だけ0.4の追加費用がかかること。`gain` と `score` を分ける意味がここで現れる。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    ActiveQuerySelector selector(4, 2, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    const std::array<bool, 2> send_right{false, true};
    auto loss = [](bool right, std::size_t h) {
        const bool parcel_is_right = h >= 2;
        if (right == parcel_is_right) return 0.0;
        return right ? 1.0 : 4.0;
    };

    auto cost = [](std::size_t cut) { return cut == 2 ? 0.4 : 0.0; };
    const auto result = selector.select_for_decision(queries, send_right, loss, cost);
    if (result.best && result.best->score > 0)
        std::cout << "cut=" << queries[result.best->index] << ", " << *result.best << '\n';
    else
        std::cout << "skip\n";
}
```

実行結果（GCC 12.2）

```text
cut=1, {index=0, gain=0.25, score=0.25}
```

第4引数 `cost(cut)` は質問値から有限な費用を返す。`loss` と同じ単位を使う。省略時はすべて0。境界2の `gain` は依然0.5で、`score` は $0.5-0.4=0.1$。境界1は「いいえ」なら0番と確定するので、そこで誤配送の損失が消える。質問後の平均損失は0.25で、費用は0、したがって `score=0.25` となり境界1が勝つ。

今回は「聞かない」場合の改善を0として、`score > 0` のときだけ検査を選んだ。質問を必ず一つ選ぶルールならこの条件は不要。全てのスコアが負でも、候補が評価できればライブラリはその中で最大のものを返す。`*result.best` は選ばれた `Choice` 単体で、そのままストリームに渡せる。

## 6. 質問の進め方を変える

### 発展⑫｜2問使えるなら最初にどれを聞くか

**発展⑧からの変更**は、ラベルを引き出し番号そのものにし、最後の正答率を2問分で評価すること。重みは等確率、質問候補は境界1、2、3とする。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    ActiveQuerySelector selector(4, 2, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    auto label = [](std::size_t h) { return h; };  // 今回は引き出しそのものを当てる。
    const auto one = selector.select_for_accuracy(queries, label);
    const auto two = selector.select_for_accuracy_plan(queries, label, 2);
    const auto cut = queries[two.best->index];
    std::cout << "one=" << queries[one.best->index] << ", two=" << cut << '\n';
    std::cout << two << '\n';

    if (!selector.observe(cut, 1)) return 1;
    std::vector<std::size_t> remaining(queries.begin(), queries.end());
    std::erase(remaining, cut);  // この例では各質問値は一意。
    const auto next = selector.select_for_accuracy(remaining, label);
    std::cout << "after yes=" << remaining[next.best->index] << '\n';
}
```

実行結果（GCC 12.2）

```text
one=1, two=2
best={index=1, gain=0.75, score=0.75}, evaluated=3, timed_out=false, turns=2
after yes=3
```

1. `label(h)` が `h` をそのまま返すので、「ラベルを当てる」は「引き出しを当てる」と同じ。1問だけなら、どの境界でも二つの非空グループに分かれる。各グループで1個ずつ当てられるので正答率は $2/4$。同点は元の候補順で決まり、`one` は境界1になる。
2. `select_for_accuracy_plan(queries, label, 2)` の `2` は**これから使う質問の合計数**で、最初の質問も含む。境界2を先に聞けば、「いいえ」では次に境界1、「はい」では境界3を聞くことで、必ず正体を当てられる。境界1から始めて「はい」と言われると3候補が残り、残り1問で区別できるのは最大2通りである。
3. `turns=2` は戻り値が評価した手数。`gain=0.75` は質問前の正答率 $1/4$ から、2問後の正答率1までの改善。最初の1問だけで0.75改善するという意味に読むと、価値を過大評価する。
4. 返るのは最初に聞く質問。例では実回答を `1` として `observe` し、`std::erase` で使った境界を除いてから残り1問を選び直した。候補値の重複に意味があるデータでは、発展①のように**選んだ位置だけ**を消す。

**先読みの前提。** `turns` は正の整数で、候補位置の数を超えた分は切り詰める。同じ枝で同じ候補位置は2回使わない。どの回答が来ても残りの質問は合法であり、同一の仮説のもとで各回の観測は条件付き独立、すなわち「真の世界が決まれば、前回の偶然の誤差を次回に持ち越さない」と仮定する。毎回同じ故障で必ず逆を答える装置なら、その故障状態も仮説に含めるなど、モデル側で相関を表す必要がある。

### 発展⑬｜候補が多いとき、共通の標本で絞る

**最小例からの変更**は、引き出しを32個、質問候補を31個に増やし、仮説の一部で候補を概算してから、少数の質問だけを精査すること。目的は `select` と同じ、仮説全体の情報利得である。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <numeric>
#include <random>
#include <vector>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    ActiveQuerySelector selector(32, 2, predict);

    std::vector<std::size_t> queries(31);
    std::iota(queries.begin(), queries.end(), std::size_t{1});
    std::mt19937 rng(42);
    const auto result = selector.select_screened(queries, 6, 3, rng);
    std::cout << "cut=" << queries[result.best->index] << '\n';
    std::cout << result << '\n';
}
```

実行結果（GCC 12.2）

```text
cut=15
best={index=14, gain=0.99718, score=0.99718}, evaluated=3, timed_out=false, screened=31, approximate=false
```

| 引数・出力 | この例での意味 |
|---|---|
| `queries` | `iota` で1から31までを入れた質問列 |
| `samples=6` | 粗評価の標本数を決める正の予算。同じ段階の質問には共通の標本を使う。二段階で絞る場合は、候補ごとの標本数に差を付ける |
| `finalists=3` | 粗評価を通過し、全有効仮説で精査する質問数の上限。正の整数 |
| `rng` | 呼び出し側の乱数器への参照。`42` は初期シード。同じ環境・初期状態・候補順で時間制限を設けなければ結果を再現できる。連続して使うと乱数器は進む |
| `screened=31`、`evaluated=3` | 初回の粗評価を終えた数と、精査を終えた数 |
| `approximate()` | `best` があり、まだ精査が一つも終わっていないときに真。出力の `approximate=false` は、返した**利得**が全仮説での評価値であることを、この完走例では示す |

全候補を精査すれば境界16がちょうど半分に分け、1ビットを得る。例の出力は境界15、約0.99718ビットである。落選した質問は再比較されないので、`approximate()==false` でも全候補で最適という保証はない。標本数が有効仮説数以上、精査数が候補数以上、または回答が1種類なら、通常の `select` に切り替わり `screened=0` になる。

### 発展⑭｜期限内の結果を受け取り、安全に質問値を取り出す

**最小例からの変更**は `Options` を最後に渡すこと。相対予算と、複数の呼び出しで共有できる絶対期限を一緒に設定する。動作を毎回再現できるよう、この例では絶対期限をあえて現在時刻に置く。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <chrono>
#include <cstddef>
#include <iostream>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) {
        return h >= cut;
    };
    ActiveQuerySelector selector(4, 2, predict);
    const std::array<std::size_t, 3> queries{1, 2, 3};

    using Clock = std::chrono::steady_clock;
    decltype(selector)::Options opt;
    opt.time_limit_us = 2'000;
    opt.deadline = Clock::now();  // この例では共通の絶対期限が既に到来。
    const auto result = selector.select(queries, opt);

    std::cout << result << '\n';
    const auto index = result.index_or(0);
    std::cout << "fallback cut=" << queries[index] << '\n';
}
```

実行結果（GCC 12.2）

```text
best=none, evaluated=0, timed_out=true
fallback cut=1
```

- `time_limit_us` は呼び出しごとの相対予算。ここでは2,000マイクロ秒、つまり2ミリ秒。非負の整数を指定し、未指定は `std::nullopt`。
- `deadline` は `std::chrono::steady_clock::time_point` の絶対期限。既定値は `time_point::max()`。両方設定した場合は早い方が有効。この例では最初の確認時点で期限に達する。本番で複数ターン共通の期限を設けるなら、開始時に `Clock::now() + std::chrono::milliseconds(50)` などで一度だけ作り、同じ値を渡せる。
- `best` は完了候補があれば値を持つ。途中終了でも `best` があれば使える。`index_or(0)` は `best` が空なら**こちらが指定した位置0**を返すので、ここでは境界1にフォールバックする。候補列が空のときは `index_or` の値で列にアクセスせず、そのターンは質問を送らない。
- 空の候補列は `evaluated=0, timed_out=false`。非空の列で最初の完了前に期限が来ると、この例のように `evaluated=0, timed_out=true`。先読みなら `turns` も、粗評価付きなら `screened` と `approximate()` も併せて読む。時間確認は協調的で、実行中のユーザー関数を途中で強制終了する機能はない。

### 発展⑮｜質問自体に名前と精度を持たせる

**発展③からの変更**は、同じ境界を測る2台のセンサーを質問候補にすること。境界の数値だけを候補にすると、どちらの機器を使うかを表せない。小さい構造体をそのまま質問にできる。

```cpp
#include "active_query_selector_v11.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <string_view>

struct Sensor {
    std::string_view name;
    std::size_t cut;
    double accuracy;
};

int main() {
    const std::array queries{
        Sensor{"A", 2, 0.7},
        Sensor{"B", 2, 0.9},
    };
    auto predict = [](std::size_t h, const Sensor& sensor) {
        return h >= sensor.cut ? sensor.accuracy : 1.0 - sensor.accuracy;
    };
    ActiveQuerySelector selector(4, 2, predict);

    const auto result = selector.select(queries);
    const Sensor& chosen = queries[result.best->index];
    std::cout << "sensor=" << chosen.name << ", gain=" << result.best->gain << '\n';
    if (!selector.observe(chosen, 1)) return 1;
}
```

実行結果（GCC 12.2）

```text
sensor=B, gain=0.531004
```

`Sensor::name` は実機を識別する名前、`cut` は測定境界、`accuracy` は正しい向きを返す確率。`predict(h, sensor)` の第2引数はこの構造体への参照である。BはAと同じ境界2で、正しく答える確率が0.9と高いため選ばれる。`index` で元の構造体を取り出せば、送信先の名前も分かる。`observe(chosen, 1)` には選んだ機器の仕様をそのまま渡せる。

一般に質問列・行動列には、個数が取得でき、`queries[i]`・`actions[j]` のように位置で取り出せるものを使う。モデルは選択時に `const` の状態で呼び出せるようにする。重い予測表を参照キャプチャする場合、その表はセレクターが使用する間は生存していなければならない。モデルの呼び出し回数・順序は評価法や打ち切りで変わる。実機への送信、乱数による実回答の生成、ログを使った状態の進行は、`select` が返った後に行う。

### 呼び出し先の早見表

`opt` は以下の全選択メソッドで省略でき、そのときは時間無制限。`queries` と `actions` の各要素は整数でもユーザー定義型でもよい。各例では引数を名前付きの変数にしてある。

| 呼び出し | 戻り値と用途 | 実例 |
|---|---|---|
| `ActiveQuerySelector(n, k, model)` / `ActiveQuerySelector(weights, k, model)` | 等確率 / 指定した重みで初期化。`n>0`、`k>0`。仮説番号は0始まり | 最小、② |
| `select(queries, opt)` | `Result`。仮説全体の情報利得 | 最小、③、④ |
| `select_for_target(queries, label, opt)` / `select_for_accuracy(queries, label, opt)` | `Result`。整数ラベルの情報利得 / 期待正答率の増分 | ⑦、⑧ |
| `select_for_squared_error(queries, value, opt)` | `Result`。数値の期待二乗誤差の減少 | ⑨ |
| `select_for_decision(queries, actions, loss, opt)` / `select_for_decision(queries, actions, loss, cost, opt)` | `Result`。最小期待損失の改善量から費用を引いて比較 | ⑩、⑪ |
| `select_for_accuracy_plan(queries, label, turns, opt)` | `PlanResult`。最初の質問と、評価した深さ `turns` | ⑫ |
| `select_screened(queries, samples, finalists, rng, opt)` | `ScreenedResult`。粗評価・精査つき情報利得 | ⑬ |
| `observe(q, y)` / `observe_log_likelihood(log_like)` | `bool`。実回答または観測の対数尤度を反映できたか | ①、③～⑥、⑫、⑮ |
| `weights()` / `reset(weights)` | 正規化重みの読み取り専用ビュー / 重みを再初期化（戻り値 `void`） | ①、② |
| `active_query::integer_bands(edges, log_mass)` | 隣接する境界で区切った回答の確率配列 | ⑤ |

`Choice`・`Result`・`PlanResult`・`ScreenedResult` は、いずれも `std::ostream` に挿入できる。数値の表示精度は呼び出し側のストリーム設定に従い、改行も呼び出し側で付ける。`PlanResult`・`ScreenedResult` でも `Result` と同じ `best`、`evaluated`、`timed_out`、`index_or` を利用できる。

## 付録　ライブラリ実装

### A. 全体の流れ

1. **状態を持つ。** セレクターはモデルと仮説の重みを保持する。呼び出し側が状態本体を持つ場合は、モデルが仮説番号をキーに参照する。重みを指定して初期化すると、最大の重みで割ってから正規化し、大きな値の和のオーバーフローを避ける。
2. **目的に応じた前計算をする。** 情報利得なら回答別の集計領域、ラベル目的なら仮説から区分への対応、意思決定なら行動損失を準備する。期限があれば、この準備時間も計測に含む。
3. **候補を評価する。** 仮説の重みと予測を合わせて質問を採点し、完了した候補のうち最も高い `score` を記録する。同じスコアなら元の列で手前の候補が優先される。計算上の小さな負の利得は0に丸める。`evaluated` は完了扱いの候補数で、全候補が自明に同点と分かる場合などは、モデルの実呼び出し回数とは一致しない。
4. **呼び出し側が1問を実行する。** 実回答が来たら `observe` または `observe_log_likelihood` が重みを更新する。質問評価中に計算した仮の回答と、次回に持ち越す実際の事後分布は区別される。

以下、 $Q$ は候補質問数、 $N$ は仮説総数、 $M$ は現在の表示重みが正の仮説数、 $K$ は回答数、 $G$ は有効仮説に現れるラベル数、 $A$ は最終行動数とする。 $G$ はここでは個数で、第1章の利得関数 $G(q)$ は引数付きで表す。計算量の目安はモデルやユーザー関数の1回の評価を定数時間とした場合で、予測関数自体が高価ならその時間も加わる。

### B. 回答モデルと1問の情報利得

戻り値の型で、仮説1個の寄与をどう集計するかが決まる。

| モデルの戻り値 | 処理 |
|---|---|
| 整数（`bool` を含む） | それが確定回答の番号。対応する回答の箱だけに重みを加える。範囲は0以上 $K$ 未満 |
| 浮動小数点数 | $K=2$。返った値を $p$ とし、回答0・1にはそれぞれ $1-p$、 $p$ の割合で寄与させる |
| 確率列 | 要素 `pred[y]` を回答 $y$ の確率として読む。全要素は $[0,1]$、合計1。サイズ情報のないポインタを返す場合も $K$ 要素を読み出せる必要がある |

確率列 $v$ のエントロピー $H(v)$ は、各結果 $i$ が起こる確率 $v(i)$ を使って次のように表せる。確率0の項は0とする。

$$H(v)=-\sum_ {i:v(i)>0}v(i)\log_ {2}v(i)$$

`select` は、第1章の「仮説について聞く前後の不確かさの差」を、次の等価な形で計算する。 $s(q,\mathord{⋅})$ は回答番号全体の予測分布、 $p(\mathord{⋅}\mid h,q)$ は一つの仮説での回答分布。

$$G(q)=H(s(q,\mathord{⋅}))-\sum_ {h}w(h)\cdot H(p(\mathord{⋅}\mid h,q))$$

最初の項は「返事そのものはどれくらい予想しにくいか」。後ろの項は「仮説を知っていても残る測定ノイズ」。たとえばどの引き出しでも公平なコインを投げて答える装置なら、両方が1ビットで差は0になる。確定回答なら後ろの項は0。実装は各質問で回答の混合分布とノイズをまとめて集計し、確定回答では加算先を4組に分け、最後に合計する。1問の目安は確定回答で $O(M+K)$、密な確率列で $O(MK)$。

### C. ラベルの情報利得と正答率

`label(h)` を実際に現れた値ごとに連番にする。元から昇順なら1回の順走査で番号を付けられ、未整列でも値域が狭ければ出現表を使える。それ以外は並べ替える。準備は前二者で $O(M)$、最悪 $O(M\log M)$。

質問 $q$ を一つ固定する。 $z$ をラベル、 $L(h)$ を `label(h)` とし、「ラベルが $z$ で、回答が $y$」という同時確率 $J(z,y)$ を求める。ラベルの事前確率は $u(z)$ と書く。

$$J(z,y)=\sum_ {h:L(h)=z}w(h)\cdot p(y\mid h,q),\qquad u(z)=\sum_ {y}J(z,y)$$

- **ラベルの情報利得。** `select_for_target` はラベルのエントロピー、回答のエントロピー、両者の組のエントロピーから $H(u)+H(s(q,\mathord{⋅}))-H(J)$ を求める。 $H(J)$ では組 $(z,y)$ を一つの結果として扱う。
- **ラベルの正答率。** 質問前は最も多いラベルを選ぶ。質問後は、回答の列ごとに最大のラベル質量を取り、全ての列について足す。したがって利得は次式になる。

$$G(q)=\sum_ {y}\max_ {z}J(z,y)-\max_ {z}u(z)$$

発展⑧で「いいえ側の最多4、はい側の最多3」を足せたのは、各セルが発生回数に換算した同時確率だからである。一般の場合、密な予測の1問は $O(K(M+G))$。ラベルが一種類なら改善は0、各仮説がすべて別ラベルなら、情報利得では仮説全体の評価を使い、正答率では回答ごとの最大仮説質量を直接集計する。

### D. 数値の二乗誤差

$x(h)$ を `value(h)`、 $\mu$ を事前平均、 $\mu(q,y)$ を回答 $y$ の後の平均とする。質問による平均二乗誤差の減少は、「回答を聞いたら平均がどれだけ動くか」を二乗して平均した量に等しい。

$$G(q)=\sum_ {y:s(q,y)>0}s(q,y)\cdot (\mu(q,y)-\mu)^2$$

実装は各回答の確率と、各仮説の値が平均からどれだけ離れているかを組み合わせて集計する。そのため、非常に近い二つの大きな二乗誤差を最後に引く必要がない。まず最も重い仮説の値を基準にして差を取り、重みに共通の2のべき乗を掛けて小さな寄与を保つ。値や重みの桁が極端なときは `long double` の作業領域を用いる。とくに確率予測が全仮説で同じなら、平均は動かず利得は0になる。1問の目安は確定回答で $O(M+K)$、密な確率列で $O(MK)$。

### E. 行動の期待損失と質問費用

$a$ は最終行動、 $\mathcal A$ は行動の集合、 $\ell(a,h)$ は `loss(a,h)` とする。ある分布 $w$ を持って今すぐ行動するなら、各行動の損失を重み付きで平均し、最も小さいものを選べる。

$$R(w)=\min_ {a\in\mathcal A}\sum_ {h}w(h)\cdot \ell(a,h)$$

質問後には、各回答で別の行動を選んでよい。そこで各回答 $y$ について $w(h)\cdot p(y\mid h,q)$ で損失を集計し、その回答での最小値を足す。これで第1章の「聞いた後の平均損失」が求まる。質問の費用はこの後に1回だけ引く。実際に最終行動を選ぶのは観測後である。

実装では、全行動に共通する仮説ごとの損失を差し引き、質問前に最良だった行動を基準とした差に変換する。大きな金額に小さな差が乗る場合の桁落ちを減らせる。全行を保持できる場合、全仮説で基準を上回れない行動を集計から除く。損失表のキャッシュは原則1 MiB相当の行までで、収まらない行は一時行を用いて再計算する。`loss` は同じ行動・仮説に対して一貫した値を返すようにする。準備は $O(MA)$、密なモデルの全候補評価は上限の目安として $O(QMKA)$。

### F. 複数問の正答率計画

発展⑫の「境界2の回答次第で質問を変える」を一般化する。 $b(h)$ はその回答経路までの**正規化していない**仮説の重み、 $U$ はその枝でまだ使える質問位置の集合、 $d$ は残り手数とする。 $F(b,U,d)$ をその枝から得られる最終正答の確率質量と呼ぶ。根では $b=w$。残り0問では最も重いラベルを提出する。

$$F(b,U,0)=\max_ {z}\sum_ {h:L(h)=z}b(h)$$

質問 $q$ を聞くと、回答 $y$ の枝に渡すのは $b^{q,y}(h)=b(h)\cdot p(y\mid h,q)$。 $U_ {q}$ を $U$ から使った質問位置 $q$ を除いた集合とすれば、残り手数が正のときは以下の関係になる。

$$F(b,U,d)=\max_ {q\in U}\sum_ {y}F(b^{q,y},U_ {q},d-1)$$

枝の総重みにすでに回答の発生確率が入っているので、枝の値はそのまま足せる。回答の和の**内側の各枝**で次の最良質問を求められるのが、最初から固定した質問リストとの違い。`gain` は根での最終正答質量から質問前の正答率を引いた値になる。

実装は候補と有効仮説の予測を先に表にし、探索中に同じモデルを何度も呼ぶのを避ける。多値の確定回答では、その答えを出す仮説だけを子へ渡す。二値または確率列では、深さ別の作業領域に回答ごとの重みを書き込む。各枝で、今の最良値がそれ以上改善できない上限に達したら残りの候補比較を省く。全候補を使い切る深さでは最終的に集める回答の集合が同じなので、質問順が同点になる。

$D=\min(\text{turns},Q)$ とすると、深さ2以上の一般的な密な表では前計算が $O(QMK)$、探索は最悪 $O((QK)^D M)$ が目安。時間無制限なら指定深さを直接評価する。期限があれば深さ1から増やし、**少なくとも最初の質問候補を一つ最後まで評価できた最深段階**の結果を返す。`turns` はその深さ、`evaluated` はその段階の完了候補数。深い段階で全候補を評価できる前に終了することがあり、前計算中に期限が来れば `best` は空、`turns=0` になる。

### G. 多数候補の粗評価

`select_screened` は情報利得を二つの精度で比較する。標本数の設定を $S$、精査候補数を $B$ とする。

1. 与えられた標本枠に対して重みの大きい仮説を個別に残す。軽い仮説は重みを累積して区間に分け、各区間から1個を引く。同じ段階の全質問で標本を共有し、質問ごとに別の標本を引くと生じる比較の揺れを減らす。
2. まず質問を粗評価し、有望なものをヒープに残す。候補が十分に多いときは、最初におよそ半分の標本を使い、上位約4分の1だけをより大きな共通標本で再評価する。粗評価全体でのモデル予測は $QS$ 回以下に収まる。
3. 上位 $B$ 問を全有効仮説で再評価する。精査が1件でも完了したら、精査済みの値どうしで比較する。精査前に期限が来れば、すでに粗評価が完了している候補を返せる場合があり、このとき `approximate()` が真になる。

密な予測を使う場合の目安は、標本生成・粗評価・候補整理・精査を合わせて $O(M+QSK+Q\log Q+BMK)$。標本数を増やすと粗評価の精度に、精査候補数を増やすと粗評価の順位違いを拾える範囲に影響する。どちらを増やすかは、通常の `select` と同じ入力で選択・利得・所要時間を比較して決められる。

### H. 重み更新と時間切れ

`observe` は該当回答の確率を対数尤度に変換し、`observe_log_likelihood` と同じ更新に進む。二値で回答0なら `log1p(-p)` を使い、回答1の確率が極小でも精度を保つ。更新では、まず可能な仮説について観測の対数尤度を集める。全て不可能なら失敗を返し、全て同じ有限値なら確率の比が変わらないので更新を完了できる。

一般の場合は対数重みに観測の寄与を加え、最大の対数重みを基準にしてから指数を取り、合計で割る。極端な尤度が連続する場合には拡張精度の上位部分と加算誤差を保持する。「モデル上の確率が厳密に0」の仮説と、「確率が非常に小さく `double` で表示すると0」の仮説を区別するため、後者は新しい証拠で十分に有力になれば再び現れる。選択では現在の正の表示重みを持つ仮説を走査し、観測では必要に応じて対数側に残った仮説も更新する。

時間確認は候補の前後、長い走査の途中、先読みの節点などで行う。未完了の候補は返却値に混ぜない。実戦で確認したい組み合わせは、通常選択なら `best` と `timed_out`、先読みならそこに `turns` と `evaluated`、粗評価付きなら `screened` と `approximate()` である。これらは結果を `std::cerr` に1回渡すとまとめて読める。
