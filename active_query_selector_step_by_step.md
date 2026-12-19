# 能動的クエリ選択｜ActiveQuerySelector ステップバイステップガイド

**4個の引き出しのどこかに荷物がある。1問だけ聞けるなら何を聞くか。2問使えるなら最初の質問は変わるか。** このガイドでは小さな例で答えを確かめながら、最後にどの引き出しを開けるかまでを C++20 で組み立てる。

第3章の最小例、発展①〜㉑と発展③の補足は `active_query_selector_v18.hpp` だけで動く。例はすべて独立しており、入力や実回答をコード内に置いている。各例をそのまま実行し、回答を変えて比べてほしい。発展㉒は、粒子フィルタを使う人向けの補講である。

| やりたいこと | 読み始める場所 |
|---|---|
| 初めて質問を選ぶ | [第1章](#1-何を解くライブラリか)・[第2章](#2-類似ソルバーと使い分け)・[第3章](#3-最小コードで4個の引き出しに1問だけ聞く)。問題の意味と最小コード |
| 実回答を使って次を選ぶ | [第4章](#4-観測を受けて次の質問につなぐ)。発展①〜⑥で確率の予測と更新 |
| 質問にセンサーの名前や精度を持たせる | [発展③の補足](#質問自体に名前と精度を持たせる)。構造体を質問として渡す |
| 情報量、正答率、誤差、損失を使い分ける | [第5章](#5-知りたいことに合わせて質問を変える)。発展⑦〜⑪で質問と最終判断 |
| 複数回質問してから行動を決める | [第6章](#6-複数問を先読みして最初の質問を決める)。発展⑫〜⑰。特に⑯と⑰ |
| 何問先まで計算できるか調べる | [手数の決め方](#先読みの手数を決める)・[6系統の実測例](#先読みの実測例) |
| 候補数や時間の制約に対処する | [第7章](#7-多数の候補と時間制限を扱う)。発展⑱〜⑳で候補を絞り、期限内の結果を使う |
| 候補も質問回数も多い | [残りの質問を全部は先読みできないとき](#残りの質問を全部は先読みできないとき)。水位の例で候補数・深さ・時間配分を決める |
| 序盤と終盤で質問の選び方を変える | [発展㉑の実践例](#1問先の正答率が同点になる例)。64個の引き出しを6問で調べ、正答数を比べる |
| 粒子の予測を使って質問を選ぶ | [第8章](#8-補講-粒子フィルタを使う場合)。発展㉒ |
| 呼び出すメソッドを探す | [第9章](#9-目的別の早見表)。目的別の早見表 |
| 計算の仕組みを知る | [付録A〜H](#付録-ライブラリ実装)。実装と計算量 |

ほかの題材や全引数の一覧は [サンプルコード集とAPIリファレンス](./active_query_selector_samples_v18.md) を参照。

## 1. 何を解くライブラリか

### 選ぶのは次の質問

引き出しに左から 0、1、2、3 と番号を振る。「荷物が2番に入っている」という世界の候補を**仮説**と呼ぶ。最初は4通りとも同じくらいありそうだとする。引き出しごとに荷物を送る便や所要時間が決まっていれば、場所を絞ることで配送の準備にも役立つ。

質問「荷物の番号は2以上か？」の答えが「はい」なら、候補は2番と3番に絞られる。「いいえ」でも0番と1番に絞られる。一方、「番号は3以上か？」では、「はい」なら場所が確定するが、「いいえ」なら3候補が残る。聞く前には答えが分からないので、**答えごとの改善を、その答えが出る確率で重み付けした平均**で比べる。

呼び出し側が用意するのは、仮説の重み、いま聞ける質問（クエリ）、各仮説での回答の予測である。ライブラリは、次に聞く質問の位置とその価値を返す。実際の質問の送受信は呼び出し側が行う。答えを反映した後は、最も有力な仮説や、平均損失が最小の行動も求められる。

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

式中の $\sum$ は「条件に当てはまる項をすべて足す」、 $\max$ は「候補の中でいちばん大きい値を取る」という意味である。 $p(y\mid h,q)$ の縦線の右には、仮定した状況を書く。

回答に対する予測と、実際に回答が来た後の更新は、次の2式でつながる。

$$s(q,y)=\sum_ {h=0}^{N-1}w(h)\cdot p(y\mid h,q)$$

$$w^{q,y}(h)=\frac{w(h)\cdot p(y\mid h,q)}{s(q,y)}\qquad(s(q,y)>0)$$

たとえば初めは同じ重みの仮説AとBがあり、「はい」の確率がAで0.8、Bで0.4なら、「はい」を聞いた後の重みはA対Bで2対1になる。2式目の分母で割ると、この比を保ったまま全仮説の合計が1になる。

1問の生の改善量を $G(q)$、費用を引いたスコアを $S(q)$ と書く。選びたい質問 $q^{\ast}$ は、以下のスコアが最大になるもの。

$$G(q)=R(w)-\sum_ {y:s(q,y)>0}s(q,y)\cdot R(w^{q,y})$$

$$S(q)=G(q)-c(q),\qquad S(q^{\ast})=\max_ {q\in\mathcal{Q}} S(q)$$

和は起こり得る回答だけを足す。右辺の最初の $R(w)$ が「聞く前」、和の部分が「聞いた後の平均」で、その差が質問の価値である。APIの `gain` が $G$、`score` が $S$ に対応する。数式の記号とC++の変数名を同じにする必要はない。

| 欲しいもの | $R(w)$ の選び方 | 質問を選ぶAPI |
|---|---|---|
| 引き出し番号そのものについて情報を得たい | 仮説のばらつきを表す情報量（エントロピー、単位はビット） | `select`、候補が多数なら `select_screened` |
| どの配送区分なのかを知りたい | 区分の確率分布のエントロピー | `select_for_target` |
| 配送区分を1個だけ答えて当てたい | 最も有力な区分を答えたときの誤答確率 | `select_for_accuracy` |
| 所要時間を予測したい | 最善の予測値からの誤差を二乗した平均 | `select_for_squared_error` |
| 配送ミスや検査による費用を減らしたい | 選べる最終行動のうち、平均損失の最小値 | `select_for_decision` |

ビットの目安は、公平な「はい／いいえ」が解決する不確かさが1ビット。常に同じ答えを返す質問の情報利得は0ビットになる。

### 複数問なら、途中の回答に合わせて選ぶ

1問目が「はい」なら右側を、「いいえ」なら左側を詳しく調べたい。このように、**それまでの回答ごとに次の質問を決める規則**を $\pi$ と書く。最初の質問もこの規則に含める。 $D$ は今回の評価に含める質問数、 $r$ はその間に返る回答の列、 $P_ {\pi}(r)$ はその列が生じる確率である。最後の分布を $w_ {r}$、その経路で実際に聞く $D$ 問の費用の合計を $C_ {\pi}(r)$ とする。

$$G_ {D}(\pi)=R(w)-\sum_ {r:P_ {\pi}(r)>0}P_ {\pi}(r)\cdot R(w_ {r})$$

$$S_ {D}(\pi)=G_ {D}(\pi)-\sum_ {r:P_ {\pi}(r)>0}P_ {\pi}(r)\cdot C_ {\pi}(r)$$

目標は $S_ {D}(\pi)$ が最大になる規則を選ぶこと。つまり、**評価対象の質問を終えた時点の改善量**から、実際にかかる費用の平均を引いて比べる。費用がなければ改善量だけでよい。例えば2問目の費用が半々の確率で1か2、1問目が無料なら、計画の費用は平均1.5である。返ってくるのは規則の最初の質問と、計画全体の評価値である。

## 2. 類似ソルバーと使い分け

| 問題の条件 | 選択肢 | 判断の目安 |
|---|---|---|
| 場所が順序付きで、任意の境界について誤りなく質問できる。目標は最悪の質問回数を最小にして必ず特定すること | 二分探索 | $N$ 候補には最悪 $\lceil\log_ {2}N\rceil$ 問で足りる。 $d$ 回の二択で区別できるのは最大 $2^d$ 通りなので、これが最適。ここで $d$ は質問回数 |
| 仮説の確率が既知、各質問は同じ費用、誤りなし。「任意の部分集合に入っているか」を聞けて、一意に識別するまでの平均質問数を最小にしたい | ハフマン木 | 各葉が仮説、葉の深さがその仮説を当てるまでの問数になる。平均の深さを最小にできる。使用可能な質問が3個のセンサーに限定される場合は、木の分岐を実際に聞けるか確認する |
| 質問候補も仮説も列挙でき、1問の期待利得が目的 | このライブラリの全候補評価 | 時間切れがなく、指定したモデルが正しい範囲では、各候補の目的値を計算して最良を選ぶ。同じ1問・同じ目的なら、別の厳密法に替えても数学的な最適値は同じ |
| 仮説と質問を列挙でき、少数問の間は同じ世界を測定する | このライブラリの `select_plan` など | 指定手数で質問を使い切る目的なら、絞り込みも時間制限も使わずに全候補を比較できる。質問を先に一括発注するなら、許される組を一つの質問、回答の組を一つの回答として列挙できる（サンプル集の例22） |
| 観測を受け続けて状態を推定したい。位置が移動し、候補の生成や入れ替えも必要 | 粒子フィルタ | ありそうな状態を標本（粒子）として持ち、それらを動かして推定を更新する。ある時点の粒子・重みと観測モデルを用意できれば、次にどこを測るかをこのライブラリで選べる（発展㉒） |
| 行動によって世界が変わる、次に合法な行動が変わる、途中の報酬も重要 | 部分観測の逐次計画、モンテカルロ計画 | 状態遷移・報酬・観測を扱う計画器が候補。静止した世界について、残った質問がどの分岐でも使え、少数問後の情報や判断の改善が目的なら本ガイドの先読みを使える |

「1問で最大の情報」と「正体が判明するまでの最少質問数」は異なる目的である。たとえば、最後に1回当てる競技なら、1ビットを得たことより、正答率が何ポイント上がったかが直接の評価になる。ハフマン木と状態遷移を伴う計画の背景は、次の資料で読める。[Princeton『Algorithms』のハフマン符号](https://algs4.cs.princeton.edu/lectures/keynote/55DataCompression-2x2.pdf)・[Poole & Mackworth の部分観測意思決定過程](https://www.artint.info/3e/html/ArtInt3e.Ch12.S5.html)

## 3. 最小コードで4個の引き出しに1問だけ聞く

[active_query_selector_v18.hpp](./active_query_selector_v18.hpp) と、以下のどれか一つを保存した `example.cpp` を同じフォルダに置く。発展㉒だけは `particle_filter_v12.hpp` も必要になる。各コードブロックには必要な宣言と `main` がすべて含まれる。GCC での実行方法は全例共通。

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-expansion-to-defined example.cpp -o example
./example
```

サンプル一式を展開した場合は、`examples/g00.cpp` が最小例、`g01.cpp` から `g22.cpp` が発展①〜㉒に対応する。発展③の補足は `examples/g03b.cpp`、64個の引き出しを調べる発展㉑は `examples/g21.cpp` である。ヘッダのあるフォルダからは次のように実行できる。`-I.` でカレントディレクトリをヘッダの検索先に加えている。

```sh
g++ -std=c++20 -O2 -I. examples/g16.cpp -o example
./example
```

最初は仮説を4個、回答を2種類に固定する。質問の値 `cut` が2なら「荷物の番号は2以上か？」という意味である。

```cpp
#include "active_query_selector_v18.hpp"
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

**実行結果**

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
#include "active_query_selector_v18.hpp"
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
    std::cout << "drawer=" << selector.most_likely_hypothesis() << '\n';
}
```

**実行結果**

```text
cut=2, answer=1, weights= 0 0 0.5 0.5
cut=3, answer=1, weights= 0 0 0 1
drawer=3
```

1. `actual_drawer=3` は回答装置の代役にだけ使う。`result.best` を確認してから選んだ質問値 `cut` を取り出す。`answer` はその質問に対する実回答の番号である。
2. `observe(cut, answer)` の第1引数には、実際に聞いた質問値を渡す。たとえば初回は `observe(2, 1)`。0番・1番ではこの答えが起こらず、2番・3番に半分ずつの重みが残る。全仮説と矛盾する回答なら `false` が返り、それまでの分布を保つ。この実演では矛盾した時点で終了する。
3. `weights()` は元の仮説順の正規化済み重みを `std::span<const double>` で返す。ビューを使うのは次の更新・`reset` までとし、履歴が必要なら値をコピーしておく。
4. `erase` は同じ質問を1回しか使えないという**この例のルール**。`select` 自体は重みや候補列を変更しない。2問目の列は `{1, 3}` なので、位置1から取得する質問は今度は3になる。
5. `most_likely_hypothesis()` で、今いちばん重い仮説の番号を得る。同点なら小さい番号を返す。1問目直後なら2と3が同じ確率なので2、2問目直後なら3になる。

### 発展②｜最初から有力な仮説がある

**最小例からの変更**は、コンストラクタの第1引数を仮説数から重みの列に替えること。荷物が0番に置かれることが多いと分かっている場面を考える。

```cpp
#include "active_query_selector_v18.hpp"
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

**実行結果**

```text
weighted cut=1
reset cut=2
```

`prior{4, 2, 1, 1}` は、番号順の「ありそうな度合い」。合計8なので、確率は $4/8, 2/8, 1/8, 1/8$ になる。境界1なら0番の確率が半分、残りの合計も半分。この場合は個数を1対3に分けた方が、質問の回答を確率で半分ずつに分けられる。

`selector(prior, 2, predict)` の `2` は引き続き回答の種類数。仮説数は `prior.size()` から決まる。重みは有限・非負、配列は非空で、少なくとも一つは正とする。0は最初から除外してよい仮説を表す。`reset(new_weights)` は新しい事前分布でやり直すときに使う。仮説数も変更できる。その場合、モデル・ラベル表なども新しい仮説番号に対応するようにしておく。

### 発展③｜たまに外れる二値センサー

**最小例からの変更**は `predict` の戻り値。10回に1回は逆を答えるセンサーでは、同じ場所でも回答が揺れる。「はい」が出る確率を返し、回答後の重みも観察する。

```cpp
#include "active_query_selector_v18.hpp"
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
    const auto p = selector.answer_probabilities(cut);  // 測定前の回答確率。
    std::cout << "P(no)=" << p[0] << ", P(yes)=" << p[1] << '\n';
    if (!selector.observe(cut, 1)) return 1;
    std::cout << "weights=";
    for (double w : selector.weights()) std::cout << ' ' << w;
    std::cout << '\n';
}
```

**実行結果**

```text
cut=2, gain=0.531004
P(no)=0.5, P(yes)=0.5
weights= 0.05 0.05 0.45 0.45
```

`double` を返すモデルは `K=2` 専用で、その値が**回答1の確率**になる。実際に条件を満たすときは `0.9`、満たさないときでも誤って「はい」を返す確率が `0.1`。ライブラリは1からこの値を引いて回答0の確率を求める。ここで乱数を引いて回答を一つ返すと、それは別のモデルになる。

`predict(h, cut)` は仮説を一つ固定した予測。`answer_probabilities(cut)` は全仮説を現在の重みで平均した予測で、長さ2の配列を返す。境界2なら「はい」の確率は $(0.1+0.1+0.9+0.9)/4=0.5$。`p[0]` は「いいえ」、`p[1]` は「はい」の確率である。ここまでは重みが変わらない。

境界2で「はい」が出た後、2番の重みは $(1/4)\times 0.9 \div 0.5=0.45$。0番の重みも0.05残る。正確なセンサーと同じ質問を選んでいても、利得は1ビットから約0.531ビットに下がる。誤答の可能性があると、答えを受け取った後も不確かさが残るためである。

#### 質問自体に名前と精度を持たせる

**発展③の補足。** 「番号は2以上か」を、正しく答える確率が70%のセンサーAと90%のセンサーBのどちらで調べるとよいだろうか。どちらも境界は2なので、`cut` だけでは区別できない。名前、境界、精度をまとめた `Sensor` を一つの質問として渡してみよう。

```cpp
#include "active_query_selector_v18.hpp"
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

**実行結果**

```text
sensor=B, gain=0.531004
```

1. `Sensor` の `name` は機器の名前、`cut` は測定する境界、`accuracy` は正しい回答を返す確率。`queries` の各要素に、この三つをまとめて入れる。
2. `predict(h, sensor)` は第2引数で機器の情報を参照として受け取る。例えばBでは、荷物の番号が2以上なら「はい」の確率は0.9、2未満なら0.1になる。
3. `result.best->index` は質問列での位置。この例では、同じ境界をより正確に測れるBが選ばれる。`queries` から取り出した `chosen` の名前を見て機器を選び、「はい」と返ったら `observe(chosen, 1)` に同じ機器の情報を渡す。

### 発展④｜「左・同じ・右」の3種類を報告する

発展③の最初の例と同じく、質問には数値を一つ渡す。**今回の変更**は、回答数を3にして、各回答の確率を並べて返すこと。今度は `cut` をセンサーを置く位置と読み、荷物がその左か、同じ位置か、右かを測る。

```cpp
#include "active_query_selector_v18.hpp"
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
    const auto p = selector.answer_probabilities(cut);
    std::cout << "answers=" << p[0] << ' ' << p[1] << ' ' << p[2] << '\n';
    if (!selector.observe(cut, 1)) return 1;  // 「同じ位置」と報告された。
    std::cout << "weights=";
    for (double w : selector.weights()) std::cout << ' ' << w;
    std::cout << '\n';
}
```

**実行結果**

```text
cut=1
answers=0.275 0.275 0.45
weights= 0.0909091 0.727273 0.0909091 0.0909091
```

番号0は「左」、1は「同じ」、2は「右」。`predict` は長さ3の `p` を作り、正しい位置関係の確率を0.8、他の二つを各0.1にする。たとえば `h=0, cut=1` なら `{0.8, 0.1, 0.1}`。各値は0以上1以下で、合計は1になる。`observe(cut, 1)` の `1` は受け取った回答番号で、ここでは「同じ」を意味する。

**回答番号の意味はモデルの作者が決める。** 各行は `predict(h, 1)`、最下行は `answer_probabilities(1)` である。横に読むと、ある場所でどの答えが返るかが分かる。実回答を受けたら、今度はその列を縦に読む。

| 仮説 | 回答0「左」 | 回答1「同じ」 | 回答2「右」 |
|---|---:|---:|---:|
| 0番 | 0.8 | 0.1 | 0.1 |
| 1番 | 0.1 | 0.8 | 0.1 |
| 2番 | 0.1 | 0.1 | 0.8 |
| 3番 | 0.1 | 0.1 | 0.8 |
| 質問前の予測 | 0.275 | 0.275 | 0.45 |

`observe(1, 1)` は各行の回答1の列を使う。1番なら、以前の重みとその列の値を掛け、全行での合計で割るので $(0.25\cdot 0.8)/0.275=8/11$ になる。

最初に選ばれた `cut=1` に対してこの回答が来ると、1番の重みは他のそれぞれの8倍になる。予測表を事前に作る場合は、`std::array` の参照や `std::span<const double>` など、回答番号で読める長さ $K$ の確率列も使える。

### 発展⑤｜整数の測定値を回答番号にまとめる

**発展④からの変更**は、3個の確率を作る方法。センサーが符号付きの整数を返すとしよう。真の距離 `h - cut` に、測定誤差 −1、0、+1 がそれぞれ確率0.25、0.5、0.25で加わる。符号だけを回答に残したい。

```cpp
#include "active_query_selector_v18.hpp"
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
    const auto choice = selector.select(queries);
    const auto cut = queries[choice.best->index];
    std::cout << choice << '\n';
    const int reading = -1;  // 実際に届いた整数。
    const std::size_t y = reading < 0 ? 0u : (reading == 0 ? 1u : 2u);
    if (!selector.observe(cut, y)) return 1;
    std::cout << "cut=" << cut << ", answer=" << y << '\n';
}
```

**実行結果**

```text
p=0.25 0.5 0.25
best={index=0, gain=0.719361, score=0.719361}, evaluated=3, timed_out=false
cut=1, answer=0
```

- `edges{-5, 0, 1, 6}` は**昇順で重複のない境界**。隣り合う2個から1区間を作るので回答数は3になる。区間は順に `[-5, 0)`、`[0, 1)`、`[1, 6)`。この例の全測定値を含む。
- `log_mass(lo, hi)` は、**両端を含む**整数区間の確率の自然対数を返す関数。たとえば最初の呼び出しの引数は −5 と −1。各 `reading` がその範囲にあれば対応する確率を足す。`noise + 1` は誤差 −1、0、+1 を配列の添字0、1、2に移す。
- `active_query::integer_bands(edges, log_mass)` は対数を通常の確率に戻した `std::array<double, 3>` を返す。確率0の区間では `log_mass` に負の無限大を返させると、配列の該当要素は0になる。この関数は帯の外に落ちた確率を再配分しない。実際の観測モデルでも、帯全体で確率が1になるよう境界や端の扱いを決める。
- `predict(2, 2)` の真の距離は0。符号はそのまま誤差の符号になり、左・同じ・右の順に出力が `0.25 0.5 0.25` になる。ここを単独で点検してから `select` に渡すと、境界の1ずれを見つけやすい。

仮説の位置は0〜3の4個、センサーを置ける位置は1〜3の3個で、両者は異なる。選ばれた位置は1。実測値 −1 は最初の区間なので、`observe(1, 0)` として取り込む。実測の整数をそのまま回答番号にしないようにしよう。

### 発展⑥｜質問列にない観測で重みを更新する

**発展③からの変更**は、記録済みの別センサーの通知を取り込むこと。ここでは「右側を示す通知が来た」という事実がすでにある。その通知は、荷物が右側なら0.8、左側なら0.2の確率で発生する。

```cpp
#include "active_query_selector_v18.hpp"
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
    std::cout << "weights=";
    for (double w : selector.weights()) std::cout << ' ' << w;
    std::cout << '\n';
}
```

**実行結果**

```text
updated=true
accepted impossible=false
weights= 0.1 0.1 0.4 0.4
```

`observe_log_likelihood(log_like)` の引数は、仮説番号 `h` から**今回実際に起きた観測の自然対数尤度**を返す関数。尤度とは「その仮説の世界で今回の観測がどれだけ起きやすいか」で、更新後の仮説の確率とは役割が違う。初期確率が等しい今回は、0.2、0.2、0.8、0.8を合計2で割って表示の重みになる。

`std::log` は自然対数。情報利得の単位をビットにする底2の対数とは使い分ける。有限の対数尤度、または不可能を表す負の無限大を返せる。仮説間で合計が1になるように尤度を作る必要はない。全仮説に共通の定数を対数尤度に足しても、正規化後の比率は同じ。二度目の呼び出しでは全ての観測確率を0にしたため `false` になり、最初の更新結果が残る。`observe(q, y)` で取り込んだ同じ証拠をこの方法でも入れると二重計上になる。

## 5. 知りたいことに合わせて質問を変える

### 発展⑦｜引き出しが違っても配送区分が同じならまとめる

**発展②からの変更**は、関心の対象を仮説番号から整数の**ラベル**にすること。ここから引き出しを配送センターの保管棚と考える。引き出しごとに配送区分が決まっていて、0番と2番の荷物は同じ便で運ぶ。便を準備する人にとって、0番と2番を区別する必要はない。

| 引き出し $h$ | 0 | 1 | 2 | 3 |
|---|---:|---:|---:|---:|
| 今回の重み | 1 | 4 | 3 | 2 |
| 配送区分 `labels[h]` | 0 | 1 | 0 | 2 |

```cpp
#include "active_query_selector_v18.hpp"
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
    std::cout << "drawer=" << selector.most_likely_hypothesis()
              << ", label=" << selector.most_likely_label(label) << '\n';
}
```

**実行結果**

```text
cut=3, bits=0.721928
drawer=1, label=0
```

`select_for_target(queries, label)` の第1引数はこれまでと同じ質問列。第2引数の `label(h)` が区分の整数IDを返す。同じIDの仮説の重みを合計すると、区分0・1・2の確率は0.4、0.4、0.2になる。IDは連番でなくても、負でもよい。

ここではまだ聞いていない。`most_likely_hypothesis()` は単独で重み4の引き出し1を返す。一方、`most_likely_label(label)` は重みをまとめてから比べる。区分0と1がともに4で並ぶため、小さい**ラベル値**の0を返す。最有力の仮説を一つ選んでそのラベルを読む方法とは、結果が異なる。

境界3は「区分2か、それ以外か」を誤りなく分ける。境界2を聞くと、区分0が境界の両側に存在する。境界3で「はい」になる確率は0.2で、この枝の区分は確定。「いいえ」の確率は0.8で、この枝には重み4対4の2区分が残り、不確かさは1ビットになる。質問前の約1.522ビット（付録Bの式）から質問後の平均 $0.2\times 0+0.8\times 1=0.8$ ビットを引くと、出力の約0.722ビットが得られる。

### 発展⑧｜最後に配送区分を一つ答えて、当たる確率を上げる

**発展⑦と比べて、質問の評価基準を変え、回答後の提出まで進める。** 重みもラベルも予測も同じまま、「1区分だけ答えたときの正答率」に目標を切り替える。

```cpp
#include "active_query_selector_v18.hpp"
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
    if (!selector.observe(queries[result.best->index], 1)) return 1;
    std::cout << "label=" << selector.most_likely_label(label) << '\n';
}
```

**実行結果**

```text
cut=2, gain=0.3
label=0
```

`select_for_accuracy(queries, label)` の引数は発展⑦と同じ。ここでの `gain` は正答率の**増分**で、0.3なら30パーセントポイント上がる。もとの正答率は、最多区分を選ぶので0.4。以下は各回答で最多の区分を選ぶと当たる重みを、10個分の重みで数えたもの。

| 質問 | 「いいえ」で当たる重み | 「はい」で当たる重み | 質問後の平均正答率 | 正答率の改善 | 発展⑦の情報利得 |
|---|---:|---:|---:|---:|---:|
| 境界1 | 1 | 4 | 0.5 | 0.1 | 0.144ビット |
| 境界2 | 4 | 3 | 0.7 | **0.3** | 0.675ビット |
| 境界3 | 4 | 2 | 0.6 | 0.2 | **0.722ビット** |

たとえば境界2の「いいえ」は引き出し0・1。区分1と答えると重み4が当たる。「はい」は引き出し2・3で、区分0と答えると重み3が当たる。合わせて $7/10$ なので境界2が選ばれる。この例では `observe(2, 1)` の後に `most_likely_label(label)` を呼ぶ。残る重みは区分0と2で3対2だから、提出する値は0となる。

### 発展⑨｜数値の予測誤差を小さくする

**発展⑧からの変更**は、区分番号に代えて、仮説ごとの所要時間を渡すこと。計算を追いやすいよう事前分布は最小例の等確率に戻す。

```cpp
#include "active_query_selector_v18.hpp"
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
    std::cout << "before=" << selector.mean(value) << '\n';
    if (!selector.observe(queries[result.best->index], 0)) return 1;
    std::cout << "after=" << selector.mean(value) << '\n';
}
```

**実行結果**

```text
cut=3, gain=15.1875
before=13.25
after=11
```

`select_for_squared_error(queries, value)` の `value(h)` は有限な実数。`minutes` は引き出し0から順に10分、11分、12分、20分を返す。二乗誤差を小さくする予測値は、現在の重みを使った所要時間の平均である。

質問前の予測は13.25分、二乗誤差の平均は15.6875分²。境界3で「はい」なら20分で確定し、「いいえ」なら10、11、12分の平均11分を答える。質問後の平均二乗誤差は0.5分²、差は出力どおり15.1875分²。`gain` は分²の改善量で、`mean(value)` の戻り値は分単位の重み付き平均である。同じ関数を観測前と観測後に呼べば、13.25分から11分に変わる。予測値を整数の候補から選ぶ制約があるなら、次の発展例のように候補ごとの損失を比べる。

### 発展⑩｜最終行動の選び間違いに異なる損失を付ける

**発展⑧の正解・不正解を、行動ごとの損失に拡張**する。荷物は同じ4個の引き出しにあり、作業員を左と右のどちらに送るかを決める。左側は引き出し0・1、右側は2・3である。

```cpp
#include "active_query_selector_v18.hpp"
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

    std::cout << "before=" << selector.decide(send_right, loss) << '\n';
    const auto result = selector.select_for_decision(queries, send_right, loss);
    std::cout << "cut=" << queries[result.best->index] << ", gain=" << result.best->gain << '\n';
    if (!selector.observe(queries[result.best->index], 0)) return 1;
    const auto decision = selector.decide(send_right, loss);
    std::cout << "after=" << decision << '\n';
    std::cout << (send_right[decision.index] ? "right" : "left") << '\n';
}
```

**実行結果**

```text
before={index=1, expected_loss=0.5}
cut=2, gain=0.5
after={index=0, expected_loss=0}
left
```

`select_for_decision(queries, send_right, loss)` では、質問列に加えて**最終行動の列**と**損失関数**を渡す。`send_right` の `false` は左へ送る、`true` は右へ送る行動。`loss(right, h)` の第1引数は行動の**値**、第2引数は真の仮説番号。正しく送れば0、不要なのに右へ送れば1、右に送るべきときに左へ送れば4の損失とした。質問があるときは最終行動を少なくとも一つ用意する。

質問前に左へ送る場合の期待損失は $4\times 1/2=2$、右へ送る場合は $1\times 1/2=0.5$。現時点の最善は一律に右へ送ること。境界2を聞けば正しい側へ送れるので損失は0になり、質問の価値は0.5になる。

| いつ何を呼ぶか | どの列の位置か | この例での意味 |
|---|---|---|
| 聞く前に `decide(send_right, loss)` | `send_right[1]` | 今なら右。`expected_loss=0.5` |
| `select_for_decision` | `queries[1]` | 聞くなら境界2。`gain=0.5` |
| `observe(2, 0)` の後に `decide(send_right, loss)` | `send_right[0]` | 左で確定。`expected_loss=0` |

`decide` は今の重みで最良の行動を選ぶ。第1引数は空でない行動列、第2引数は選択時と同じ損失関数。戻り値 `Decision` の `index` は**行動列**の位置で、同点なら先頭を優先する。`expected_loss` は選んだ行動の平均損失である。

### 発展⑪｜質問費用を引き、聞かずに済ませる判断も加える

**発展⑩からの変更**は、境界2の検査だけ0.4の追加費用がかかること。`gain` と `score` を分ける意味がここで現れる。

```cpp
#include "active_query_selector_v18.hpp"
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
    if (result.best && result.best->score > 0) {
        const auto cut = queries[result.best->index];
        std::cout << "cut=" << cut << ", " << *result.best << '\n';
        if (!selector.observe(cut, 0)) return 1;
    } else {
        std::cout << "skip\n";
    }
    const auto decision = selector.decide(send_right, loss);
    std::cout << (send_right[decision.index] ? "right" : "left") << '\n';
}
```

**実行結果**

```text
cut=1, {index=0, gain=0.25, score=0.25}
left
```

第4引数 `cost(cut)` は質問値から有限な費用を返す。`loss` と同じ単位を使う。省略時はすべて0。境界2の `gain` は依然0.5で、`score` は $0.5-0.4=0.1$。境界1は「いいえ」なら0番と確定するので、そこで誤配送の損失が消える。質問後の平均損失は0.25で、費用は0、したがって `score=0.25` となり境界1が勝つ。

今回は「聞かない」場合の改善を0として、`score > 0` のときだけ検査を選んだ。質問を必ず一つ選ぶルールならこの条件は不要。全てのスコアが負でも、候補が評価できればライブラリはその中で最大のものを返す。`*result.best` は選ばれた `Choice` 単体で、そのままストリームに渡せる。

今回は実際に「いいえ」を受け取って左を選んだ。検査を見送る場合も、同じ `decide` をそのまま呼べる。そのときは質問前の重みが使われる。

## 6. 複数問を先読みして最初の質問を決める

### 発展⑫｜2問使えるなら最初にどれを聞くか

**発展⑧からの変更**は、ラベルを引き出し番号そのものにし、最後の正答率を2問分で評価すること。重みは等確率、質問候補は境界1、2、3とする。

```cpp
#include "active_query_selector_v18.hpp"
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
    if (!selector.observe(remaining[next.best->index], 0)) return 1;
    std::cout << "drawer=" << selector.most_likely_label(label) << '\n';
}
```

**実行結果**

```text
one=1, two=2
best={index=1, gain=0.75, score=0.75}, evaluated=3, timed_out=false, turns=2
after yes=3
drawer=2
```

1. `label(h)` が `h` をそのまま返すので、「ラベルを当てる」は「引き出しを当てる」と同じ。1問だけなら、どの境界でも二つの非空グループに分かれる。各グループで1個ずつ当てられるので正答率は $2/4$。同点は元の候補順で決まり、`one` は境界1になる。
2. `select_for_accuracy_plan(queries, label, 2)` の `2` は**これから使う質問の合計数**で、最初の質問も含む。境界2を先に聞けば、「いいえ」では次に境界1、「はい」では境界3を聞くことで、必ず正体を当てられる。境界1から始めて「はい」と言われると3候補が残り、残り1問で区別できるのは最大2通りである。
3. `turns=2` は戻り値が評価した手数。`gain=0.75` は質問前の正答率 $1/4$ から、2問後の正答率1までの改善。最初の1問だけで0.75改善するという意味に読むと、価値を過大評価する。
4. 返るのは最初に聞く質問。例では実回答を `1` として `observe` し、`std::erase` で使った境界を除いてから残り1問を選び直した。候補値の重複に意味があるデータでは、発展①のように**選んだ位置だけ**を消す。
5. 続けて境界3で「いいえ」を受けたので、該当するのは2番だけ。最後の `most_likely_label(label)` は2を返す。

**先読みの前提。** 先読みを使う6系統のメソッドで共通の条件がある。`turns` は正の整数で、候補位置の数を超えた分は切り詰める。どの深さまで計算するかは[第7章](#先読みの手数を決める)で見積もれる。同じ枝で同じ候補位置は2回使わない。どの回答が来ても残りの質問を実行でき、同一の仮説のもとで各回の観測は条件付き独立、すなわち「真の世界が決まれば、前回の偶然の誤差を次回に持ち越さない」と仮定する。毎回同じ故障で必ず逆を答える装置なら、その故障状態も仮説に含めるなど、モデル側で相関を表す必要がある。

### 発展⑬｜2問で引き出し全体の情報を得る

発展⑫は「最後に一つ当てる」ことを重視した。ここでは、どの引き出しにありそうか、分布全体の不確かさを減らしたい。最小例の `select(queries)` に手数を加えた `select_plan(queries, 2)` を使う。仮説自体が対象なので `label` は不要である。

```cpp
#include "active_query_selector_v18.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) { return h >= cut; };
    ActiveQuerySelector selector(4, 2, predict);
    std::vector<std::size_t> queries{1, 2, 3};

    const auto plan = selector.select_plan(queries, 2);  // 今から2問で得る情報量。
    if (!plan.best) return 1;
    const auto i = plan.best->index;
    const auto cut = queries[i];
    std::cout << "first=" << cut << ", bits=" << plan.best->gain << '\n';
    if (!selector.observe(cut, 1)) return 1;  // 1問目は「はい」。
    queries.erase(queries.begin() + static_cast<std::ptrdiff_t>(i));

    const auto next = selector.select_plan(queries, 1);  // 残り1問。
    if (!next.best) return 1;
    const auto second = queries[next.best->index];
    std::cout << "second=" << second << ", bits=" << next.best->gain << '\n';
    if (!selector.observe(second, 0)) return 1;  // 2問目は「いいえ」。
    std::cout << "drawer=" << selector.most_likely_hypothesis() << '\n';
}
```

**実行結果**

```text
first=2, bits=2
second=3, bits=1
drawer=2
```

等確率の4択を特定するには2ビット分の情報が必要である。境界2で「はい」と聞くと、2番と3番の等確率の二択になり、残る不確かさは1ビット。境界3で「いいえ」と聞けば2番に絞れる。最初に表示された2ビットは2問分の合計であり、次の1ビットを足して3ビットと数えると、最後の質問を二度数えてしまう。

`plan.best->index` を取り出し、質問して `observe` を呼び、選んだ位置を消す。`static_cast<std::ptrdiff_t>(i)` は列の先頭から進む距離に合わせた型変換である。残り1問では `select_plan(queries, 1)` と `select(queries)` が同じ評価をする。

### 発展⑭｜単独では役立たない質問から始める

発展⑬の引き出しに、偶数なら青、奇数なら赤のシールが貼ってある。今知りたいのはシールの色だけ。`label(h)` は2で割った余りを返し、青を0、赤を1とする。発展⑦の `select_for_target` と、同じ引数に残り手数を足した `select_for_target_plan` を比べよう。

```cpp
#include "active_query_selector_v18.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) { return h >= cut; };
    ActiveQuerySelector selector(4, 2, predict);
    std::vector<std::size_t> queries{1, 2, 3};

    auto label = [](std::size_t h) { return h % 2; };  // 偶数は0、奇数は1。
    const auto one = selector.select_for_target(queries, label);
    const auto plan = selector.select_for_target_plan(queries, label, 2);
    const auto i = plan.best->index;  // 非空の候補列を、時間制限なしで評価している。
    std::cout << "one=" << queries[one.best->index] << ", two=" << queries[i]
              << ", bits=" << plan.best->gain << '\n';

    if (!selector.observe(queries[i], 1)) return 1;
    queries.erase(queries.begin() + static_cast<std::ptrdiff_t>(i));
    const auto next = selector.select_for_target(queries, label);
    if (!selector.observe(queries[next.best->index], 0)) return 1;
    std::cout << "label=" << selector.most_likely_label(label) << '\n';
}
```

**実行結果**

```text
one=1, two=2, bits=1
label=0
```

| 最初の境界 | 「いいえ」に残る色 | 「はい」に残る色 | 残り1問で必ず判明するか |
|---|---|---|---|
| 1 | 青 | 赤・青・赤 | 右側の3個は、どこで切っても片側に両色が残る |
| 2 | 青・赤 | 青・赤 | 左なら境界1、右なら境界3で区別できる |
| 3 | 青・赤・青 | 赤 | 左側の3個を1問では区別できない |

境界2は、どちらの返事でも色の割合が半々のまま。単独の情報利得は0で、1問なら境界1と3が同点になり先頭の1を選ぶ。一方、2問なら境界2から始めて色を特定でき、1ビット得られる。実回答が「はい」なので、次は残りの質問に対して `select_for_target` を呼ぶ。境界3で「いいえ」なら、青の0を提出できる。

### 発展⑮｜2問後の予測誤差を減らす

発展⑨の所要時間に戻る。重みもデータもそのままで、1問で予測する場合と、2問で予測する場合を比べる。`select_for_squared_error_plan` には、質問列、所要時間を分単位で返す `value`、今回を含む残り手数を順に渡す。

```cpp
#include "active_query_selector_v18.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) { return h >= cut; };
    ActiveQuerySelector selector(4, 2, predict);
    std::vector<std::size_t> queries{1, 2, 3};

    const std::array minutes{10.0, 11.0, 12.0, 20.0};
    auto value = [&](std::size_t h) { return minutes[h]; };
    const auto one = selector.select_for_squared_error(queries, value);
    std::cout << "one=" << queries[one.best->index] << '\n';

    const std::array<std::size_t, 2> replies{1, 0};  // 順に「はい」「いいえ」。
    for (std::size_t t = 0; t < replies.size(); ++t) {
        const auto left = replies.size() - t;
        const auto plan = selector.select_for_squared_error_plan(queries, value, left);
        if (!plan.best) return 1;
        const auto i = plan.best->index;
        std::cout << "cut=" << queries[i] << ", gain=" << plan.best->gain << '\n';
        if (!selector.observe(queries[i], replies[t])) return 1;
        queries.erase(queries.begin() + static_cast<std::ptrdiff_t>(i));
    }
    std::cout << "minutes=" << selector.mean(value) << '\n';
}
```

**実行結果**

```text
one=3
cut=2, gain=15.6875
cut=3, gain=16
minutes=12
```

`replies` は実機から届く回答を順番に並べたもの。`t` はこれまでに受け取った個数、`left` は2、1と減る。1問で終わるなら20分だけを分ける境界3がよい。2問なら境界2で二つずつに分ければ、次の1問でどの所要時間も特定できる。

最初の改善は15.6875分²。実際に「はい」と聞いた後には12分と20分が半々で残り、平均は16分、平均二乗誤差は16分²になる。**特定の返事によって、一時的に平均二乗誤差が増えることもある。** 最初の値は全ての返事を平均した見込みだからである。次に境界3で「いいえ」を受け、`mean(value)` が12分を返す。

### 発展⑯｜2回質問してから、開ける引き出しを決める

発展⑩で扱った「どちらに作業員を送るか」を、4個から一つ開ける問題に広げる。引き出し0、1、2、3の名前をA、B、C、Dとし、正解なら損失0、外すと100とする。2問とも無料。ここでは `ActiveQuerySelector` だけで質問と判断を完結させる。

```cpp
#include "active_query_selector_v18.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) { return h >= cut; };
    ActiveQuerySelector selector(4, 2, predict);
    std::vector<std::size_t> queries{1, 2, 3};

    const std::array actions{'A', 'B', 'C', 'D'};  // 選べる引き出しの名前。
    auto loss = [&](char drawer, std::size_t h) { return drawer == actions[h] ? 0 : 100; };
    const std::array<std::size_t, 2> replies{1, 0};

    for (std::size_t t = 0; t < replies.size(); ++t) {
        const auto left = replies.size() - t;
        const auto plan = selector.select_for_decision_plan(queries, actions, loss, left);
        if (!plan.best) return 1;
        const auto i = plan.best->index;  // 質問列での位置。
        std::cout << "cut=" << queries[i] << ", gain=" << plan.best->gain
                  << ", score=" << plan.best->score << '\n';
        if (!selector.observe(queries[i], replies[t])) return 1;
        queries.erase(queries.begin() + static_cast<std::ptrdiff_t>(i));
    }
    const auto d = selector.decide(actions, loss);  // 行動列の位置と期待損失。
    std::cout << "open=" << actions[d.index] << ", loss=" << d.expected_loss << '\n';
}
```

**実行結果**

```text
cut=2, gain=75, score=75
cut=3, gain=50, score=50
open=C, loss=0
```

1. `actions` は最終的に選べる文字の列。`loss(drawer, h)` は選んだ文字と、本当の場所の名前 `actions[h]` を比較する。質問の候補 `queries` はこれまでどおり数値の境界である。
2. `select_for_decision_plan(queries, actions, loss, left)` は、残り `left` 問が終わったときに最も小さくできる平均損失を考える。いま開けると4回中3回外す見込みなので、平均損失は75。境界2から始めると2問後には0にでき、`gain=75` になる。
3. `queries[i]` の質問だけを実行する。答えが「はい」ならCとDが残る。`observe` で確率を更新した後、質問列から使用済みの位置だけを消し、今度は残り1問で選び直す。最後の1問では `select_for_decision(queries, actions, loss)` と書いてもよい。
4. 境界3に「いいえ」と返ったのでCに確定する。`decide(actions, loss)` を呼ぶのは、最後の実回答を反映した後。`actions[d.index]` が開ける名前、`d.expected_loss` が残った期待損失である。実回答が途中までしか得られない場合でも、その時点でこの呼び出しができる。

正答率を上げる発展⑫と同じ質問になるのは、今回の損失がどの間違いでも一律100だからである。間違い方で損失が変わるときや、正体の候補と行動の候補が異なるときにも、この書き方を使える。

### 発展⑰｜回答ごとに変わる2問目の費用も含める

発展⑯の境界1、2、3に料金1、0、2を設定する。`cost(cut)` は質問の値を添字に使っているので、料金表の先頭は使わない0を置く。`select_for_decision_plan` の引数は `left` の**後ろ**に `cost` を加える。今回は必ず2回聞くルールである。

```cpp
#include "active_query_selector_v18.hpp"
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    auto predict = [](std::size_t h, std::size_t cut) { return h >= cut; };
    ActiveQuerySelector selector(4, 2, predict);
    std::vector<std::size_t> queries{1, 2, 3};

    const std::array actions{'A', 'B', 'C', 'D'};  // 選べる引き出しの名前。
    auto loss = [&](char drawer, std::size_t h) { return drawer == actions[h] ? 0 : 100; };
    auto cost = [](std::size_t cut) { return std::array{0, 1, 0, 2}[cut]; };
    const std::array<std::size_t, 2> replies{1, 0};

    for (std::size_t t = 0; t < replies.size(); ++t) {
        const auto left = replies.size() - t;
        const auto plan = selector.select_for_decision_plan(queries, actions, loss, left, cost);
        if (!plan.best) return 1;
        const auto i = plan.best->index;  // 質問列での位置。
        std::cout << "cut=" << queries[i] << ", gain=" << plan.best->gain
                  << ", score=" << plan.best->score << '\n';
        if (!selector.observe(queries[i], replies[t])) return 1;
        queries.erase(queries.begin() + static_cast<std::ptrdiff_t>(i));
    }
    const auto d = selector.decide(actions, loss);  // 行動列の位置と期待損失。
    std::cout << "open=" << actions[d.index] << ", loss=" << d.expected_loss << '\n';
}
```

**実行結果**

```text
cut=2, gain=75, score=73.5
cut=3, gain=50, score=48
open=C, loss=0
```

まず境界2を聞く場合について、実際に起こる4通りをすべて書き出してみよう。各行の確率は4分の1である。

| 真の場所 | 境界2への回答 | 次の境界 | 2問目への回答 | 開ける場所 | 合計料金 |
|---|---|---:|---|---|---:|
| 0 | いいえ | 1 | いいえ | A | 1 |
| 1 | いいえ | 1 | はい | B | 1 |
| 2 | はい | 3 | いいえ | C | 2 |
| 3 | はい | 3 | はい | D | 2 |

- **1問目を選ぶとき。** どの経路でも正解できるので `gain=75`。料金は平均 $(1+1+2+2)/4=1.5$。したがって `score=73.5` となる。
- **境界2で「はい」の後。** CとDの二択を確定させる価値は50。境界3の料金が2なので、残りの `score` は48である。
- **最後。** 今回の経路で払った料金は2。`decide` の `expected_loss=0` は開け間違いの期待損失だけである。収支を記録するなら、実行した質問の料金を別に足す。サンプル集の例26でこの処理を実演する。

**手数の上限だけがある場合。** 先読みは指定した手数を使い切る前提で、費用のために自動停止する機能はない。例えば無料で1回休めるなら、必ず回答0を返して費用0の質問を候補に入れると、その選択も評価できる。何回でも休める場合は残り手数分の位置を用意する（例30）。途中で休んでも状態や料金が変わらないことが前提である。

## 7. 多数の候補と時間制限を扱う

質問できる回数が多くても、先読みは短く区切れる。まず計算時間を見積もり、発展⑱〜⑳で候補の絞り込みと期限の扱いを学ぶ。次に、[水位の例](#残りの質問を全部は先読みできないとき)で、回答を受けるたびに次の1問を選び直す手順を追う。最後に発展㉑で、64個の引き出しを6問で調べ、質問の選び方によって正答数がどう変わるかを確かめる。

### 先読みの手数を決める

**まず2問で測り、次の1問を足す余裕があるかを見積もろう。** `turns` には今回の質問を含めて正の整数を渡す。質問候補が $Q$ 個なら、実際に計画する深さ $D$ は最大 $Q$ 問。これを超える指定は $Q$ に切り詰められる。あと10回聞けても、毎回10問先まで計算する必要はない。

#### 次の1問で何倍になるか

候補が10個、回答が「はい・いいえ」の2種類なら、1問目の質問と回答の組は $10\cdot 2=20$ 通り。各組からは、1問目に使った位置を除く9個を次の質問にできる。回答も2種類あるので、2問目までの経路は最大 $20\cdot 9\cdot 2=360$ 通りになる。実際に聞くのは1経路だけだが、最初の質問を選ぶために他の可能性も調べる。

回答の種類数を $K$、ちょうど $d$ 問分の質問と回答の並びをすべて数えた本数を $L_ {d}$ とする。最初は何も聞いていない1通り。1問増やすたびに、**未使用の候補数と回答の種類数を掛ける**。

$$L_ {0}=1,\qquad L_ {d+1}=L_ {d}\cdot(Q-d)\cdot K$$

| 質問候補数 $Q$ | 回答数 $K$ | 1問 | 2問 | 3問 | 4問 |
|---:|---:|---:|---:|---:|---:|
| 10 | 2 | 20 | 360 | 5,760 | 80,640 |
| 10 | 3 | 30 | 810 | 19,440 | 408,240 |
| 30 | 2 | 60 | 3,480 | 194,880 | 10,523,520 |

これは末端の経路数の目安で、`evaluated` はその深さで比較した**最初の質問の件数**である。例えば1行目の3問で、5,760通りを調べても `evaluated` は10。実際には確率0の回答を省けたり、途中で正解が確定したりする。

#### 手元の時間に換算する

表の1行目で、2問から3問へは $(10-2)\cdot 2=16$ 倍、3問から4問へは $(10-3)\cdot 2=14$ 倍が目安になる。各回答がどの仮説でも起こり得るときは、同じ入力で測った時間にこの倍率を掛けてみる。例えば2問で1 msなら、3問で約16 msと見積もる。

[サンプル集の例32](./active_query_selector_samples_v18.md#32-先読みの手数と実行時間を測る) で水位の候補を128通りとし、`select_plan` を測ると、2問で約0.0893〜0.0904 ms、3問で約1.21〜1.31 ms、4問で約17.4〜18 ms だった。**1回の選択に50 ms使えるなら、この測定例では4問を試せる。** 実行環境や入力で時間は変わる。1問版には専用の処理があるので、まず2問を小さな入力で試し、実際の候補数でも測る。制限ぎりぎりで使う場合は、負荷の大きい入力で何度か測って最長時間も確認し、観測更新や入出力の時間を残そう。

| 条件 | 見積もりの調整 |
|---|---|
| 重みが正の仮説が $M$ 個 | 各経路で全仮説を調べるとき、作業量の目安は $L_ {D}\cdot M$。確定回答で仮説を絞れるほど軽くなることがある |
| `select_for_decision_plan` で最終行動が $A$ 個 | 各経路で全行動を比較するなら $L_ {D}\cdot M\cdot A$。実際に使う損失関数で測る |
| `select_screened_plan` で2問以上 | 発展⑲のように絞り込むときは、残す候補数 $F=\min(Q,\max(\text{finalists},D))$ を $Q$ の代わりに使う。粗評価の時間は別にかかる。深さを変えて $F$ も変わる場合は最初から数え直す |

**全候補を使い切る場合は例外。** $D=Q$ なら、どの順で聞いても使う質問は同じで、得られる情報の期待値や合計費用も変わらない。実装は順序の比較を省くが、確率的な回答の組は最大 $K^D$ 通り残る。絞り込み後に $D=F$ になる場合も同様。期限を指定すると浅い深さから調べるので、全問を使う深さに到達する前に時間切れになることもある。

**残り手数と先読みの深さを分ける。** 例えばあと5回質問でき、3問までなら時間に収まるときは、各回の `turns` を順に3、3、3、2、1とする。毎回、返った最初の1問だけを実行し、`observe` で実回答を反映して使った位置を除く。発展⑯なら、`left` の代わりに `std::min<std::size_t>(left, 3)` を先読みに渡す。評価値には指定した範囲より先の損益は含まれず、5問全体で最適になる保証はない。時間制限があるときは、発展⑳の期限と代替候補を用意する。毎回の候補数と深さの決め方は[水位の例](#残りの質問を全部は先読みできないとき)、6系統を同じ入力で比べた結果は[付録Fの実測例](#先読みの実測例)を参照。

### 発展⑱｜候補が多いとき、共通の標本で絞る

**最小例からの変更**は、引き出しを32個、質問候補を31個に増やし、仮説の一部で候補を概算してから、少数の質問だけを精査すること。目的は `select` と同じ、仮説全体の情報利得である。

```cpp
#include "active_query_selector_v18.hpp"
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

**実行結果**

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

### 発展⑲｜絞り込んだ候補の中で2問を計画する

発展⑱と同じ標本予算と乱数の種を使う。`select_screened_plan(queries, 6, 3, 2, rng)` の `2` は手数で、`finalists` と乱数器の間に置く。比較用の `select_plan` は全候補での結果を確かめるために呼んでいる。

```cpp
#include "active_query_selector_v18.hpp"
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
    const auto result = selector.select_screened_plan(queries, 6, 3, 2, rng);
    if (!result.best) return 1;
    std::cout << "cut=" << queries[result.best->index] << '\n';
    std::cout << result << '\n';
    const auto full = selector.select_plan(queries, 2);  // この小さな例での比較用。
    std::cout << "full cut=" << queries[full.best->index] << ", bits=" << full.best->gain << '\n';
}
```

**実行結果**

```text
cut=14
best={index=13, gain=1.42167, score=1.42167}, evaluated=3, timed_out=false, turns=2, screened=31, approximate=false
full cut=16, bits=2
```

`screened=31` は最初に1問の情報利得で採点した件数。上位3問の中で、1問目とその回答に応じた2問目を探す。`turns=2` は2問分の値、`evaluated=3` はその深さで比較した最初の質問の数である。`best->index` は元の31問の列を指す。

全候補を使えば境界16の後に8か24で分け、4通りの等確率の組を作れる。境界16の近くばかりを残すと、2問目に8や24を使えない。このため、例のように `approximate=false` でも約1.42ビットしか得られないことがある。手数を増やす際は、`finalists` を十分に取るか、小さな問題で全候補版と比べよう。

2問以上では、精査する候補数は最低でも指定手数まで引き上げられる。また、`samples` が有効仮説数以上なら、全仮説で1問ずつ採点してから絞る。候補の絞り込み自体を省きたいときは `select_plan` を使う。

### 発展⑳｜期限内の結果を受け取り、安全に質問値を取り出す

**最小例からの変更**は `Options` を最後に渡すこと。相対予算と、複数の呼び出しで共有できる絶対期限を一緒に設定する。動作を毎回再現できるよう、この例では絶対期限をあえて現在時刻に置く。

```cpp
#include "active_query_selector_v18.hpp"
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
    auto label = [](std::size_t h) { return h; };
    const auto plan = selector.select_for_accuracy_plan(queries, label, 2, opt);
    std::cout << plan << '\n';
}
```

**実行結果**

```text
best=none, evaluated=0, timed_out=true
fallback cut=1
best=none, evaluated=0, timed_out=true, turns=0
```

- `time_limit_us` は呼び出しごとの相対予算。ここでは2,000マイクロ秒、つまり2ミリ秒。非負の整数を指定し、未指定は `std::nullopt`。
- `deadline` は `std::chrono::steady_clock::time_point` の絶対期限。既定値は `time_point::max()`。両方設定した場合は早い方が有効。この例では最初の確認時点で期限に達する。本番で複数ターン共通の期限を設けるなら、開始時に `Clock::now() + std::chrono::milliseconds(50)` などで一度だけ作り、同じ値を渡せる。
- `best` は完了候補があれば値を持つ。途中終了でも `best` があれば使える。`index_or(0)` は `best` が空なら**こちらが指定した位置0**を返すので、ここでは境界1にフォールバックする。候補列が空のときは `index_or` の値で列にアクセスせず、そのターンは質問を送らない。
- 空の候補列は `evaluated=0, timed_out=false`。非空の列で最初の完了前に期限が来ると、この例のように `evaluated=0, timed_out=true`。先読みなら `turns` も、粗評価付きなら `screened` と `approximate()` も併せて読む。時間確認は協調的で、実行中のユーザー関数を途中で強制終了する機能はない。

最後の行は、同じ絶対期限で2問の計画を頼んだ結果である。`turns=0` は1問目の候補が一つも完成しなかった印。`turns=1` なら、2問を頼んでも1問分の値までしか返っていない。`turns=2` でも、時間切れでその深さの一部候補だけを比較している場合がある。

### 残りの質問を全部は先読みできないとき

**まず、最後に採点される量に合った1問版で、最終回答まで通してみよう。** 次に、毎回の候補を少数に絞った2問先読みを試す。この二つを、同じ回数だけ質問した後の成績と、使った時間で比べる。序盤に同点が多ければ、後で役に立つ情報を集める方法も試す価値がある。

#### 8回聞けるとき、今回いくつ先まで読むか

水位を調べる境界が127個、質問はあと8回、各回答は「はい」「いいえ」とする。次の三つを別々に決める。

| 数 | 例 | 何を変えるか |
|---|---:|---|
| 実際に聞ける残り回数 $T$ | 8 | 問題で決まる。1回聞いたら1減らす |
| 今回の計画に残す質問数 $F$ | 最大8 | どの質問の組み合わせを比較するかを決める。全候補を使えば $F=Q$ |
| 先読みの上限 $H$ | 2 | 何問後の状態で良し悪しを判定するかを決める |

まず $T$ と候補数を確認し、どちらかが0なら最終判断に進む。そうでなければ、今回使う候補を選び、深さ $D=\min(T,H,F)$ で計画する。8問を最後まで使えて毎回2候補以上残るなら、指定する深さは **2、2、2、2、2、2、2、1**。毎回、先頭の1問だけを聞く。このように、実回答を受け取るたびに先読みの範囲を1問ずつ先へずらす。`select_screened_plan` では内部で `finalists` が少なくとも `turns` まで引き上げられるので、呼び出し側で先に `turns` を抑える。

1. 未使用の質問から、**現在の** `weights()` に合う候補を作る。前回の絞り込みで落ちた質問も再び候補にできる。
2. 今回の1問を選んで送る。2問目は、あり得る回答ごとに1問目の価値を測るためのもの。まだ送らない。
3. 実回答で `observe` を1回だけ呼び、成功を確認する。使った位置だけを元の候補列から除き、残り回数を1減らす。失敗時はモデルと回答の対応を確認する。
4. 残りがあれば手順1に戻る。最後の回答を反映してから `decide`、`mean`、`most_likely_label` などで提出値を決める。

例えば「はい」の後で、水位がかなり高そうだと分かったら、次の候補は高い水位の近くに集め直せる。ただし最初の計画は、その時点で渡した候補だけで2問目を評価する。次回新しく加える候補の効果までは見込めない。

**回答によって次に使う質問を変えたいなら、深さよりも多く候補を残そう。** 2候補だけで2問読むと、計画上は両方を必ず使う。どちらから聞いても同じ評価になるので、1問目は候補順で決まる。例えば境界32、64、96を残せば、64への返事によって次を32か96から選べる。

**すべて聞くことが決まっている場合。** 残った全候補を必ず1回ずつ聞き、順序が観測や費用に影響せず、途中の報酬もないなら、未使用の順に聞いて最後に判断すればよい。全問の結果がそろう前に止められるときや、回答で合法な質問が変わるときには、この省略は使えない。

#### 候補を増やすか、もう1問深くするか

水位を調べる127個の境界をすべて候補にして2問先まで読むと、末端は最大 $127\cdot126\cdot 2^2=64008$ 通り。候補を8個にすると2問先で224通り、3問先で2,688通り。候補を16個に増やして2問先なら960通りで済む。**候補を倍にする方が、1問深くするより軽い場合がある。**

| 試してみて起きたこと | 次に試すこと |
|---|---|
| 1問版で十分な成績が出る | そのまま全候補を毎回見直す。小さい利得差のために深く読む前に、最終成績の差を測る |
| 1問ずつの上位が似た質問ばかり | 境界なら現在の分布の4分の1、半分、4分の3付近を残す。対象が異なるなら種類ごとに代表を残す。[例34](./active_query_selector_samples_v18.md#34-水位の分布に沿って候補を残し設定値を決める)・[例35](./active_query_selector_samples_v18.md#35-種類ごとに代表を残してランプを読む) |
| 単独では無意味な質問が組になると効く | 発展⑭のように、組を両方とも残して2問以上読む。1問の上位だけで候補を落とすと、深くしても取り戻せない |
| 仮説数も質問数も多く、全候補の1問評価も重い | 仮説全体の情報が目的なら `select_screened` を試す。標本の違いで順位がぶれるときは `samples` を増やし、後続質問が足りないときは `finalists` を増やす |
| 終盤に候補や有効仮説が減った | 実測して時間に入るなら、絞り込みを外して残り全問を最終目的で読む。誤測定があると、ほとんどの仮説が最後まで残ることもある |

`select_screened_plan` が評価するのは仮説全体の情報量である。意思決定には、自分で残した候補列を `select_for_decision_plan` に渡す。費用が異なるなら、安い質問や高い損失を避ける質問も候補に含め、1問版と先読み版に同じ `cost` を渡す。残りの質問が任意なら、短い先読みで `score` が負でも、もっと長い組み合わせまで損とは限らない。

#### 計算時間を残して最後まで判断する

まず、入力待ちが制限時間に含まれるかを確認する。観測更新、出力、最終判断に必要な時間を先に取っておく。例えば質問選択に使える残り時間が80 ms、残り16回なら、最初の目安は5 ms。次回は**その時点の残り時間**を15で割る。各回にも上限があれば、両方の小さい方に合わせる。[例33](./active_query_selector_samples_v18.md#33-多数の質問を残り時間に合わせて絞る) は期限と代替質問を一緒に扱う。

期限を付けた先読みは浅い段階から調べる。残り16問をそのまま指定すると、深さ2を全件調べた後に、深さ3の一部しか比較できない結果を採用することもある。`r.turns` だけでなく `r.timed_out` と `r.evaluated` を記録し、途中終了が続くなら、次回から深さや候補数を下げて比較する。`best` が空でも使える合法な代替質問を先に決めておく。

**比較するのは一連の質問を終えた後の結果。** 各回の `gain` や `score` を足すと、先読みの範囲が重複する。正答率なら最後の正誤、数値なら最後の二乗誤差、意思決定なら最終行動の損失と実際に払った全費用の合計を使う。異なる方法で質問が変わるので、同じ隠れた状態と誤りの条件で、選んだ質問に応じた回答を作り直そう。実際の比較は[サンプル集の測定表](./active_query_selector_samples_v18.md#8問を終えたときの損失と時間)にある。

### 発展㉑｜序盤は情報量で絞り、最後の2問は正答率で選ぶ

発展⑫では4個の引き出しを2問で調べた。今度は64個を6問で調べる。計算時間の都合で2問先までしか読めないとき、毎回「2問後に当たる確率」が最大になる質問を選べば、6問後に必ず正解できるだろうか。

#### 1問先の正答率が同点になる例

引き出しが0〜63番まであり、荷物はどこも同じ確率で入っている。「番号は境界以上か」と6回聞き、最後に番号を一つ答える。返事は正確で、境界1〜63は小さい順に並べる。

境界1なら、回答後に残る数は1個か63個。境界32なら、どちらの回答でも32個だ。ところが、**1回聞いた直後に番号を言い当てる確率**は、どちらも同じになる。

- 境界1なら $1/64\cdot 1+63/64\cdot(1/63)=2/64$。
- 境界32なら $32/64\cdot(1/32)+32/64\cdot(1/32)=2/64$。

先頭の境界1が同点で選ばれると、63個残ることが多い。残り5問で区別できるのは最大 $2^5=32$ 通りなので、すべての番号を必ず当てることはできない。2問先の正答率でも、回答の組を4通りにできる境界同士は同点になる。

#### 6回の質問を1問ずつ選び直す

そこで、残りが3問以上の間は、両方の回答が同じくらい出そうな境界を `select` で探す。**残り2問になったら、最終目的の正答率で残り全部を評価する。** `truth` は返事を作る役だけが使い、質問を選ぶ側には渡さない。

```cpp
#include "active_query_selector_v18.hpp"
#include <cstddef>
#include <iostream>
#include <numeric>
#include <vector>

int main() {
    using Size = std::size_t;
    constexpr Size truth = 45;  // 回答を作る役だけが知っている。
    auto predict = [](Size h, Size cut) { return h >= cut; };
    auto label = [](Size h) { return h; };  // 0〜63の番号そのものを当てる。
    ActiveQuerySelector s(64, 2, predict);
    std::vector<Size> cuts(63);
    std::iota(cuts.begin(), cuts.end(), Size{1});

    for (Size left = 6; left > 0; --left) {
        Size i;
        if (left > 2) {
            const auto r = s.select(cuts);  // 序盤は1問で番号を絞る。
            if (!r.best) return 1;
            i = r.best->index;
        } else {
            const auto r = s.select_for_accuracy_plan(cuts, label, left);  // 残り2問、次は1問。
            if (!r.best) return 1;
            i = r.best->index;
        }
        const Size q = cuts[i];
        const Size y = truth >= q;  // 実機では q を送ってから返事を読む。
        std::cout << "left=" << left << " cut=" << q << " answer=" << y << '\n';
        if (!s.observe(q, y)) return 1;
        cuts.erase(cuts.begin() + static_cast<std::ptrdiff_t>(i));
    }
    std::cout << "guess=" << s.most_likely_label(label) << '\n';
}
```

**実行結果**

```text
left=6 cut=32 answer=1
left=5 cut=48 answer=0
left=4 cut=40 answer=1
left=3 cut=44 answer=1
left=2 cut=46 answer=0
left=1 cut=45 answer=1
guess=45
```

最初の4問で64個から4個まで絞り、最後の2問で45番を特定した。

#### 6問後の正答数を比べる

隠し場所を0〜63番まで変え、どの方法でも6回質問してから番号を一つ答える。全64通りのうち、何通りで正解するかを比べた。

| 6問の選び方 | 最初の境界 | 正解した隠し場所 |
|---|---:|---:|
| 毎回、正答率で1問先 | 1 | 7 / 64 |
| 毎回、正答率で最大2問先 | 2 | 12 / 64 |
| 毎回、情報量で1問先 | 32 | 64 / 64 |
| 1問の情報量で上位8候補を残し、情報量で最大2問先 | 31 | 61 / 64 |
| 最初の4問は情報量、最後の2問は正答率 | 32 | 64 / 64 |

上位8候補の行は `select_screened_plan` で `samples=64`、`finalists=8` とした。全仮説を使って順位を付けても、境界32の近くに上位が集中し、返事に合わせて次に使いたい境界16や48が外れる。これが、1問先の全候補評価で当てられた問題を、候補を絞った2問先読みで落とし得る理由である。

この例では誤りのない二分探索だけでも全問正解できる。最初の2行では短い範囲での同点と候補の並びが成績に影響した。**常に途中で目的を変える必要はない。** 例えば荷物の色と壊れやすさが無関係なら、色がよく分かる質問を重ねても、梱包方法を決める材料は増えない。知りたい区分が決まっていれば `select_for_target`、間違いの損失に差があれば `select_for_decision` も序盤から試す。

## 8. 補講 粒子フィルタを使う場合

### 発展㉒｜ParticleFilter の粒子から次の質問を選ぶ

発展③のセンサーで、同じ荷物について2回聞く。荷物は動かず、センサーは各回独立に10%の確率で逆の答えを返す。1回目が「はい」だったら、次はどの境界で聞けばよいだろうか。

**粒子とは、あり得る状況を一つ表すデータ**である。この例では「荷物は2番にある」という粒子を整数 **2** で表す。粒子の重みは、その状況をどのくらい有力と考えるかを表す。今回は答えを手で確かめられるよう、4通りを1個ずつ用意する。実際に粒子フィルタが役立つのは、例えば荷物が多数あって、置き方をすべて列挙できないときだ。その場合は置き方の一部を粒子として持ち、観測に合わせて有力な粒子を残す。

#### 質問と観測を分担する

発展③では `selector.observe` が重みを更新した。今回は粒子と重みを `ParticleFilter` にまとめて持たせる。`ActiveQuerySelector` は、その時点の粒子と重みを使って質問を比較する。

1. **聞く前**に、各粒子で「はい」が返る確率を計算する。`selector.select` は「はい」「いいえ」の両方を考えて質問を選ぶ。
2. **聞いた後**に、選んだ境界と実際の回答を一組にして `pf.observe` に渡す。ここで初めて重みが変わる。
3. **次の質問の前**に、`selector.reset(pf.weights())` で更新後の重みを読み込む。

ここで紛らわしいのが、**粒子の番号と引き出しの番号**である。わざと引き出しの順番を入れ替えてみよう。境界2は「引き出しの番号は2以上か？」という質問だ。

| 粒子の番号 `h` | 粒子の中身 `pf.particles()[h]` | 境界2で「はい」と答える確率 |
|---|---|---|
| 0 | 2番 | 0.9 |
| 1 | 0番 | 0.1 |
| 2 | 3番 | 0.9 |
| 3 | 1番 | 0.1 |

例えば `h=0` でも、中身は2番である。発展③の `h >= cut` は、ここでは `pf.particles()[h] >= cut` に相当する。`pf.weights()[h]` も同じ粒子番号で読む。

**なぜ初期重みに `pf.weights()` を渡すのか。** 粒子番号ごとの確からしさを、推定に使っている分布と一致させるためである。ここでは4粒子とも等確率なので、初回に限れば仮説数4を渡しても同じ結果になる。すでに観測した後から質問を始めるなら、仮説数だけを渡すと、粒子ごとの重みの差を捨ててしまう。

#### 2回の質問を実行する

この例では [particle_filter_v12.hpp](./particle_filter_v12.hpp) も `example.cpp` と同じフォルダに置く。回答は実機の代わりに「はい」「いいえ」の順に与える。

```cpp
#include "active_query_selector_v18.hpp"
#include "particle_filter_v12.hpp"
#include <array>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <random>

struct Drawer {
    using Particle = int;  // 引き出しの番号。
    struct Observation {
        int cut;     // 実際に聞いた境界。
        int answer;  // 0 は「いいえ」、1 は「はい」。
    };

    std::size_t cursor = 0;

    Particle sample(std::mt19937_64&) {
        // 手計算用に、初期粒子をこの順で1個ずつ返す。
        constexpr std::array order{2, 0, 3, 1};
        return order[cursor++ % order.size()];
    }

    static double yes(int position, int cut) {
        return position >= cut ? 0.9 : 0.1;
    }

    double likelihood(int position, const Observation& o) const {
        const double p = yes(position, o.cut);
        return o.answer == 1 ? p : 1.0 - p;  // 実際の回答が出る確率。
    }
};

int main() {
    ParticleFilter<Drawer>::Param param;
    param.count = 4;        // 4個の初期粒子を作る。
    param.ess_ratio = 0;    // 今回は重みによる粒子の入れ替えを止める。
    param.move_steps = 0;   // 再探索も止め、4通りを保つ。
    ParticleFilter<Drawer> pf(Drawer{}, param);

    auto predict = [&pf](std::size_t h, int cut) {
        return Drawer::yes(pf.particles()[h], cut);  // 回答1の確率。
    };
    ActiveQuerySelector selector(pf.weights(), 2, predict);
    const std::array queries{1, 2, 3};
    const std::array answers{1, 0};

    std::cout << std::fixed << std::setprecision(4);
    for (std::size_t t = 0; t < answers.size(); ++t) {
        if (t > 0) selector.reset(pf.weights());  // 初回はコンストラクタで設定済み。

        const auto result = selector.select(queries);
        if (!result.best) return 1;
        const int cut = queries[result.best->index];  // 配列の位置から境界を取り出す。
        const int answer = answers[t];                // 実機ならここで質問して受信する。

        if (!pf.observe({cut, answer}).ok) return 1;  // 更新は粒子フィルタで1回だけ。

        std::array<double, 4> mass{};
        pf.for_each_weighted([&](int position, double weight) {
            mass[position] += weight;  // 同じ引き出しを指す粒子の重みを合計する。
        });

        std::cout << "cut=" << cut << " answer=" << answer << " mass=";
        for (double p : mass) std::cout << ' ' << p;
        std::cout << '\n';
    }
}
```

**実行結果**

```text
cut=2 answer=1 mass= 0.0500 0.0500 0.4500 0.4500
cut=3 answer=0 mass= 0.0833 0.0833 0.7500 0.0833
```

#### なぜ2問目は境界3になるのか

出力の `mass` は、引き出しの0番から3番の順に確率を並べたものだ。1問目の結果は発展③と同じだ。境界2で「はい」と聞くと、2番と3番にそれぞれ0.45の確率が集まる。

2問目も同じセンサーを使える。例えば境界3の場合、3番にある確率は0.45、それ以外は0.55なので、「はい」が返る確率は $0.45\cdot 0.9+0.55\cdot 0.1=0.46$ になる。

| 次の境界 | 条件を満たす引き出し | 「はい」が返る確率 |
|---|---|---|
| 1 | 1、2、3番 | 0.86 |
| 2 | 2、3番 | 0.82 |
| 3 | 3番 | 0.46 |

誤答率がどの境界でも同じこの例では、回答が半々に近いほど情報利得が大きい。そこで境界3を選ぶ。「いいえ」が返ると2番の重みは $0.45\cdot 0.9=0.405$、全体の合計は $1-0.46=0.54$ だから、2番にある確率は $0.405/0.54=0.75$ になる。

#### 自分の問題に移すときの注意点

- **回答の意味をそろえる。** `ActiveQuerySelector` の第2引数 `2` は回答の種類数。`predict` の `double` は常に回答1の確率で、`likelihood` は実際に返った回答の確率である。共通の `yes` を使うと、選ぶときと更新するときでセンサーの精度が食い違わない。
- **更新先を一つにする。** `selector.reset` には通常の重み `pf.weights()` を渡す。`pf.log_weights()` は対数なので使わない。セレクターは重みを内部にコピーする。`selector.observe` は呼ばず、次の選択前に `selector.reset(pf.weights())` で同期する。`pf.reset()` は初期状態からやり直す操作なので、ここで呼ぶと観測履歴まで消える。
- **粒子の入れ替えに備える。** 再サンプリングとは、重い粒子を多く残すように粒子を選び直す操作である。更新後には同じ番号の中身が変わり得る。`pf` 自体を参照で受け取り、粒子や重みを参照するビューを更新前から持ち越さない。`select` の途中でも粒子を変えない。
- **粒子の作り方を問題に合わせる。** この例の `sample` と2つの停止設定は、発展③と同じ数値を再現するためのもの。候補を標本で近似するときは初期分布に従って粒子を生成し、必要に応じて再サンプリングや再探索を使う。全粒子で実回答の確率が0なら `pf.observe` の `ok` は偽になり、観測は反映されない。回答番号の対応や、粒子が必要な候補を含んでいるかを調べよう。
- **いつの状態を測るかを決める。** 今回は荷物が動かない。測定前に動く対象なら、移動後の状態から回答を予測する。サンプル集の例31では、移動する台車でこの違いを確かめられる。

## 9. 目的別の早見表

| 何を改善するか | 今の1問を評価 | 指定した手数まで評価 | 観測後に使う例 |
|---|---|---|---|
| 仮説全体の情報 | `select` | `select_plan` | `weights()`、`most_likely_hypothesis()` |
| ラベルの情報 | `select_for_target` | `select_for_target_plan` | `most_likely_label(label)` |
| 一つ答える正答率 | `select_for_accuracy` | `select_for_accuracy_plan` | `most_likely_label(label)` |
| 二乗誤差 | `select_for_squared_error` | `select_for_squared_error_plan` | `mean(value)` |
| 費用込みの損失 | `select_for_decision` | `select_for_decision_plan` | `decide(actions, loss)` |
| 仮説全体の情報を候補を絞って評価 | `select_screened` | `select_screened_plan` | `weights()`、`most_likely_hypothesis()` |

`answer_probabilities(q)` は聞く前の予測、`observe(q, y)` は聞いた後の更新である。質問回数を使い切ったときは、右端のメソッドを直接呼べばよい。情報量を最大にする質問を選んでも、一つの仮説やラベルを当てる確率が最大になるとは限らない。

すべての選択メソッドで、最後の `Options` を省略すれば時間無制限。`Choice`、`Decision`、`Result`、`PlanResult`、`ScreenedResult`、`ScreenedPlanResult` は `std::cout` や `std::cerr` にそのまま渡せる。改行と小数の表示精度は呼び出し側で指定する。

### 質問列と行動列を渡すときの注意

- **候補の取り出し方。** 個数を取得でき、`queries[i]` や `actions[j]` で要素を取り出せる列を使う。質問に複数の値を持たせる例は[発展③の補足](#質問自体に名前と精度を持たせる)にある。
- **予測に使うデータ。** モデルは `const` の状態で呼び出せるようにする。大きな予測表を参照でキャプチャした場合、セレクターを使い終えるまで表を保持する。
- **実回答を受け取るタイミング。** モデルを呼ぶ回数や順序は評価方法や打ち切りによって変わる。実機への送信、模擬回答を作るための乱数生成、ログの読み進めは、質問を選ぶメソッドが返った後に行う。

## 付録 ライブラリ実装

### A. 全体の流れ

1. **状態を持つ。** セレクターはモデルと仮説の重みを保持する。呼び出し側が状態本体を持つ場合は、モデルが仮説番号をキーに参照する。重みを指定して初期化すると、最大の重みで割ってから正規化し、大きな値の和のオーバーフローを避ける。
2. **目的に応じた前計算をする。** 情報利得なら回答別の集計領域、ラベル目的なら仮説から区分への対応、意思決定なら行動損失を準備する。期限があれば、この準備時間も計測に含む。
3. **候補を評価する。** 仮説の重みと予測を合わせて質問を採点し、完了した候補のうち最も高い `score` を記録する。同じスコアなら元の列で手前の候補が優先される。計算上の小さな負の利得は0に丸める。`evaluated` は完了扱いの候補数で、全候補が自明に同点と分かる場合などは、モデルの実呼び出し回数とは一致しない。
4. **呼び出し側が1問を実行する。** 実回答が来たら `observe` または `observe_log_likelihood` が重みを更新する。発展㉒のように外部で推定する場合は、外部で更新した重みを次の選択までに `reset` で渡す。質問評価中に計算した仮の回答と、次回に持ち越す実際の事後分布は区別される。
5. **提出する。** 今の重みを使って仮説、ラベル、数値、行動のいずれかを求める。ここでは予測した回答で分岐を作る必要はない。

以下、 $Q$ は候補質問数、 $N$ は仮説総数、 $M$ は現在の表示重みが正の仮説数、 $K$ は回答数、 $G$ は有効仮説に現れるラベル数、 $A$ は最終行動数とする。 $G$ はここでは個数で、第1章の利得関数 $G(q)$ は引数付きで表す。計算量の目安はモデルやユーザー関数の1回の評価を定数時間とした場合で、予測関数自体が高価ならその時間も加わる。

計算は `double` で行う。値・損失・費用・累積対数尤度は、途中の差・積・二乗・総和も有限になる単位で渡す。例えば損失の単位を円から万円に変えるなら、質問費用も同じ単位にそろえる。極小の経路確率は0に丸まることがあり、ほぼ同点の候補の順位や、桁が大きく違う対数尤度の合計は丸めの影響を受ける。

### B. 回答モデルと1問の情報利得

戻り値の型で、仮説1個の寄与をどう集計するかが決まる。

| モデルの戻り値 | 処理 |
|---|---|
| 整数（`bool` を含む） | それが確定回答の番号。対応する回答の箱だけに重みを加える。範囲は0以上 $K$ 未満 |
| 浮動小数点数 | $K=2$。返った値を $p$ とし、回答0・1にはそれぞれ $1-p$、 $p$ の割合で寄与させる |
| 確率列 | 要素 `pred[y]` を回答 $y$ の確率として読む。全要素は $[0,1]$、合計1。サイズ情報のないポインタを返す場合も $K$ 要素を読み出せる必要がある |

確率列 $v$ のエントロピー $H(v)$ は、各結果 $i$ が起こる確率 $v(i)$ を使って次のように表せる。確率0の項は0とする。

$$H(v)=-\sum_ {i:v(i)>0}v(i)\log_ {2}v(i)$$

`select` は、第1章の「聞く前と聞いた後での、仮説の不確かさの差」を、次の等価な形で計算する。 $s_ {q}$ は回答番号全体の予測分布、 $p_ {h,q}$ は一つの仮説での回答分布。

$$G(q)=H(s_ {q})-\sum_ {h}w(h)\cdot H(p_ {h,q})$$

最初の項は「返事そのものはどれくらい予想しにくいか」。後ろの項は「仮説を知っていても残る測定ノイズ」。たとえばどの引き出しでも公平なコインを投げて答える装置なら、両方が1ビットで差は0になる。確定回答なら後ろの項は0。実装は各質問で回答の混合分布とノイズをまとめて集計し、確定回答では加算先を4組に分け、最後に合計する。1問の目安は確定回答で $O(M+K)$、密な確率列で $O(MK)$。

`answer_probabilities(q)` は上式の $s_ {q}$ をそのまま返す。各仮説で確率を回答の箱に加算するところまでで、エントロピーは計算しない。`integer_bands` は、渡された隣接境界を両端込みの整数区間に直して `log_mass` を呼び、指数を取って各箱の確率に戻す。

### C. ラベルの情報利得と正答率

`label(h)` を実際に現れた値ごとに連番にする。元から昇順なら1回の順走査で番号を付けられ、未整列でも値域が狭ければ出現表を使える。それ以外は並べ替える。準備は前二者で $O(M)$、最悪 $O(M\log M)$。

質問 $q$ を一つ固定する。 $z$ をラベル、 $L(h)$ を `label(h)` とし、「ラベルが $z$ で、回答が $y$」という同時確率 $J(z,y)$ を求める。ラベルの事前確率は $u(z)$ と書く。

$$J(z,y)=\sum_ {h:L(h)=z}w(h)\cdot p(y\mid h,q),\qquad u(z)=\sum_ {y}J(z,y)$$

- **ラベルの情報利得。** `select_for_target` はラベルのエントロピー、回答のエントロピー、両者の組のエントロピーから $H(u)+H(s_ {q})-H(J)$ を求める。 $H(J)$ では組 $(z,y)$ を一つの結果として扱う。
- **ラベルの正答率。** 質問前は最も多いラベルを選ぶ。質問後は、回答の列ごとに最大のラベル質量を取り、全ての列について足す。したがって利得は次式になる。

$$G(q)=\sum_ {y}\max_ {z}J(z,y)-\max_ {z}u(z)$$

発展⑧で「いいえ側の最多4、はい側の最多3」を足せたのは、各セルが発生回数に換算した同時確率だからである。一般の場合、密な予測の1問は $O(K(M+G))$。ラベルが一種類なら改善は0、各仮説がすべて別ラベルなら、情報利得では仮説全体の評価を使い、正答率では回答ごとの最大仮説質量を直接集計する。後者でモデルが浮動小数点数を返す場合は、回答0と1の最大値を長さ2の配列に保持する。複数の仮説が同じラベルを持つときは、同時確率表と回答別の集計を分け、後者を利得の計算と同時に0に戻す。

`most_likely_hypothesis()` は現在の最大重みを1回の走査で探す。`most_likely_label` は同じラベルの重みを `double` で足し、計算結果が同じなら小さいラベルを選ぶ。ラベルの集約に使った連番は内部だけのもので、利用者には元のラベル値が返る。

### D. 数値の二乗誤差

$x(h)$ を `value(h)`、 $\mu$ を事前平均、 $\mu(q,y)$ を回答 $y$ の後の平均とする。質問による平均二乗誤差の減少は、「回答を聞いたら平均がどれだけ動くか」を二乗して平均した量に等しい。

$$G(q)=\sum_ {y:s(q,y)>0}s(q,y)\cdot (\mu(q,y)-\mu)^2$$

実装は各回答の確率と、各仮説の値が平均からどれだけ離れているかを組み合わせて集計する。そのため、非常に近い二つの大きな二乗誤差を最後に引く必要がない。まず最も重い仮説の値を基準にして差を取り、その差の平均を引く。例えば水位が10001と10003なら、10001を基準にして0と2を扱える。確率モデルでは、各仮説の回答確率についても基準の仮説との差を使う。とくに確率予測が全仮説で同じなら、平均は動かず利得は0になる。1問の目安は確定回答で $O(M+K)$、密な確率列で $O(MK)$。

`mean(value)` は値と重みの積を加算誤差を補いながら集計し、重みの合計で割る。予測値を求めるだけなら、質問ごとの評価を経ずに $O(M)$ で済む。

### E. 行動の期待損失と質問費用

$a$ は最終行動、 $\mathcal A$ は行動の集合、 $\ell(a,h)$ は `loss(a,h)` とする。ある分布 $w$ を持って今すぐ行動するなら、各行動の損失を重み付きで平均し、最も小さいものを選べる。

$$R(w)=\min_ {a\in\mathcal A}\sum_ {h}w(h)\cdot \ell(a,h)$$

質問後には、各回答で別の行動を選んでよい。そこで各回答 $y$ について $w(h)\cdot p(y\mid h,q)$ で損失を集計し、その回答での最小値を足す。これで第1章の「聞いた後の平均損失」が求まる。質問の費用はこの後に1回だけ引く。実際に最終行動を選ぶのは観測後である。

実装では、全行動に共通する仮説ごとの損失を差し引き、質問前に最良だった行動を基準とした差に変換する。大きな金額に小さな差が乗る場合の桁落ちを減らせる。全行を保持できる場合、全仮説で基準を上回れない行動を集計から除く。損失表のキャッシュは原則1 MiB相当の行までで、収まらない行は一時行を用いて再計算する。`loss` は同じ行動・仮説に対して一貫した値を返すようにする。準備は $O(MA)$、密なモデルの全候補評価は上限の目安として $O(QMKA)$。

`decide` は行動ごとに現在の重みで期待損失を求め、最小の位置とその期待損失を返す。計算量は $O(MA)$。同じ仮説で全行動に共通の金額を引いても、最良行動は変わらない。ただし出力する `expected_loss` は元の損失の単位・基準である。

### F. 複数問の先読み

#### 正答率を例に、枝の値を足す

発展⑫の「境界2の回答次第で質問を変える」を一般化する。 $b(h)$ はその回答経路までの**正規化していない**仮説の重み、 $U$ はその枝でまだ使える質問位置の集合、 $d$ は残り手数とする。 $F(b,U,d)$ をその枝から得られる最終正答の確率質量と呼ぶ。根では $b=w$。残り0問では最も重いラベルを提出する。

$$F(b,U,0)=\max_ {z}\sum_ {h:L(h)=z}b(h)$$

質問 $q$ を聞くと、回答 $y$ の枝に渡すのは $b^{q,y}(h)=b(h)\cdot p(y\mid h,q)$。 $U_ {q}$ を $U$ から使った質問位置 $q$ を除いた集合とすれば、残り手数が正のときは以下の関係になる。

$$F(b,U,d)=\max_ {q\in U}\sum_ {y}F(b^{q,y},U_ {q},d-1)$$

枝の総重みにすでに回答の発生確率が入っているので、枝の値はそのまま足せる。回答の和の**内側の各枝**で次の最良質問を求められるのが、最初から固定した質問リストとの違い。`gain` は根での最終正答質量から質問前の正答率を引いた値になる。

実装は候補と有効仮説の予測を先に表にし、探索中に同じモデルを何度も呼ぶのを避ける。多値の確定回答では、その答えを出す仮説だけを子へ渡す。二値または確率列では、深さ別の作業領域に回答ごとの重みを書き込む。各枝で、今の最良値がそれ以上改善できない上限に達したら残りの候補比較を省く。全候補を使い切る深さでは最終的に集める回答の集合が同じなので、質問順が同点になる。

#### 情報量、二乗誤差、行動の計画

`select_plan`、`select_for_target_plan`、`select_for_squared_error_plan`、`select_for_decision_plan` も、正答率の先読みと同様に、回答ごとに次の質問を選ぶ。`select_screened_plan` は候補を絞った後、`select_plan` を使う。全仮説で回答分布が同じ質問は、重みを変えずに次へ進める。

**枝に渡す重み。** 例えば事前確率が0.3の仮説で、1問目に「はい」と答える確率が0.8なら、その仮説が正しくて「はい」が返る確率は $0.3\cdot 0.8=0.24$ になる。情報量の先読みでは、正答率と同じくこの0.24を次の枝へ渡す。枝の重みを足せば、その回答が返る確率になる。二乗誤差と意思決定では、値の偏差や行動を変えたときの損失差に0.3をあらかじめ掛けておき、回答の確率0.8を渡す。事前確率を二重に掛けないためである。

予測の形に合わせて、次の質問に渡すデータを減らす。確定回答では、残った仮説の番号だけでよい。確率を返すモデルでは、予測表の半分以上が0なら、正の確率と仮説番号の組だけを渡す。それ以外では仮説の並びを固定して重みを連続した配列に置き、同じ深さでは配列を使い回す。

**最後の1問。** 全仮説の重みを連続して持つ場合は、次の質問用に配列を書き出す必要がない。予測表から確率を読みながら、その場で下表の値を集計する。確定回答で仮説そのものの情報量を求める場合は、回答別の重みの合計だけで済む。例えば「はい」「いいえ」の2種類なら、二つの合計からエントロピーを求められる。一方、複数の仮説が同じラベルを持つ場合は、各回答でどのラベルがどれだけ残るかも必要になる。

| 目的 | 枝ごとに集計する量 |
|---|---|
| 仮説の情報量 | 回答列全体のエントロピーから、仮説が分かっていても残る観測ノイズの分を引く。確定回答ならノイズは0 |
| ラベルの情報量 | 同じラベルの確率を合計し、回答後と質問前のラベル確率の比の対数を、ラベルと回答列の同時確率で重み付けする。各仮説が別ラベルなら上と同じ |
| 二乗誤差 | D節の式の回答を回答列に置き換える。枝の平均と質問前の平均の差を二乗し、枝の確率を掛ける |
| 行動の損失 | 今すぐ選ぶ最善の行動を基準に、行動を替えたときの改善量を仮説ごとに保存する。枝ごとに最も改善する行動を選び、その寄与を足す |

**情報量でノイズを引く理由。** 2問目が何であっても、その質問をする時点で仮説が分かっていると仮定する。それでも回答がぶれる分は、仮説の区別には役立たない。例えばある仮説のもとで、2問目に公平なコインを投げる枝を通る確率が半分なら、その仮説のもとでこのコインが生むノイズは平均 $0.5\cdot 1=0.5$ ビットである。

`select_plan` と、各有効仮説のラベルが一意な `select_for_target_plan` では、確率モデルの各組 $(h,q)$ についてノイズの量 $H(p_ {h,q})$ を前計算できる。各分岐で、この量に仮説 $h$ とそこまでの回答列の同時確率を掛けて引き、末端では回答列の確率 $p$ に対する $-p\log_ {2}p$ を足す。条件付き独立を仮定するので、同じ質問のノイズを異なる枝でも使い回せる。予測表に加え、この表には $QM$ 個の `double` を使う。

ただし、先読み開始時の正の事前確率の最小値が $2^{-32}$ 未満なら、小さな利得が引き算で消えるのを避ける。各仮説で回答列が出る確率を全体での確率で割り、その比の底2の対数を仮説と回答列の同時確率で重み付けして、末端で直接足す。いずれも求めたい量は同じである。ごく僅かな利得差で質問を比較するときは浮動小数点の丸めの影響を受け得る。

有料の質問では、その質問をする枝に到達する確率を料金に掛けて加算する。枝で比較するのは以降の費用を引いた `score` であり、採用した計画の `gain` と費用を分けて親へ戻す。途中で仮説が一つに決まっても指定手数は減らせないため、残りは未使用の安い質問から費用を足す。意思決定の複数問計画では全有効仮説と行動の組の改善量を保存する。E節の1問用キャッシュの上限はこの表には適用されない。どの仮説でも基準行動に勝てない行動を省き、残りを最大4行動ずつまとめて集計する。同じ仮説の回答確率を使い回しながら、各行動の改善量は別々に計算できる。

**正答率の打ち切り条件が使える範囲。** 例えば二つの仮説の確率が0.8と0.2で、別のラベルを持つとする。今すぐ答えても正答率は0.8なので、完全に見分けたときの改善は最大0.2である。同じ問題で、正解なら損失0点、誤答なら損失100点とすると、今すぐ答えた場合の期待損失は20点になる。完全に見分ければ損失は0点になり、改善は20点である。正答率の上限0.2で損失の探索を止めると、さらに有利な質問を見落としかねない。情報量や二乗誤差も単位と評価式が異なるので、この上限は正答率の探索だけで使う。

#### 計算量と期限

$D=\min(\text{turns},Q)$ とする。深さ2以上で密な予測表を作る費用は $O(QMK)$。探索部分の大まかな上限は $O((QK)^D M)$、行動の損失を評価するときは $O((QK)^D MA)$。これは各段で質問を毎回 $Q$ 個選べるとした粗い見積もりである。手計算には、使った質問を引く[第7章の経路数](#先読みの手数を決める)のほうが向いている。ラベルの整理や損失表の準備、候補の絞り込みにかかる時間も別途見込む。

通常の探索では時間無制限なら指定深さを直接評価する。期限があれば深さ1から増やし、**少なくとも最初の質問候補を一つ最後まで評価できた最深段階**の結果を返す。`turns` はその深さ、`evaluated` はその段階の完了候補数。深い段階で全候補を評価できる前に終了することがあり、前計算中に期限が来れば `best` は空、`turns=0` になる。

#### 先読みの実測例

第7章の水位センサーを使い、6系統のメソッドで「最初の質問を一つ選び終えるまで」を測った。水位は0～127の128通りで等確率。質問候補は10刻みの境界10～100の10個。水位が境界以上なら回答1の確率は $7/8$、未満なら $1/8$ とした。どの回答が来ても、どの仮説も残る。

| メソッド | 2問 | 3問 | 4問 | 5問 | 6問 |
|---|---:|---:|---:|---:|---:|
| `select_plan` | 0.089 | 1.19 | 16.6 | — | — |
| `select_for_target_plan` | 0.13 | 2.13 | 28.9 | — | — |
| `select_for_accuracy_plan` | 0.0589 | 0.921 | 13.5 | 165 | — |
| `select_for_squared_error_plan` | 0.0587 | 0.888 | 12.7 | — | — |
| `select_for_decision_plan` | 0.103 | 1.55 | 22.1 | — | — |
| `select_screened_plan` | 0.0511 | 0.229 | 1.39 | 5.87 | 0.0482 |

単位は **ms**。横線は未計測。Linux、AMD EPYC 7763、GCC 14.2、C++20、`-O2`、単一スレッド、期限なし。各条件で7回の中央値を求め、プログラムを3回実行して得た3個の中央値のうち、真ん中の値を載せた。サンプル集の例32とは別に測ったため、同じ条件でも時間には多少の差がある。ラベルは水位を16段階ずつに分けた8区分、二乗誤差の対象は水位そのもの。意思決定では設定値16、48、80、112から一つ選び、水位との差の絶対値を損失とした。質問費用は0である。

- **50 msを一つの目安にする。** この測定では、候補を絞らない5系統とも4問の中央値が50 msに収まった。5問まで測った正答率では、5問の中央値が50 msを超えた。自分の問題では、[第7章の見積もり](#先読みの手数を決める)から始め、使うメソッドと実際の入力で確かめる。
- **絞り込みの6問が5問より速い理由。** `select_screened_plan` だけは、全128仮説で10問を順位付けし、上位6問を残した。5問なら、どれを使わずに残すかが回答次第で変わる。6問なら残した6問を全部聞くので、順序の比較を省ける。ここでは候補を絞る時間も計測に含む。最初の順位付けで落とした4問は、先読みの対象から外れている。
- **期限を付けると浅い深さも調べる。** 上の6問の時間は、直接6問の評価を始める場合の値。期限を指定すると1～5問の評価も経る。期限付きの呼び出しが同じ時間で終わるとは限らない。

サンプル一式の `examples/plan_times.cpp` がこの比較用プログラムである。展開先で `g++ -std=c++20 -O2 -I. examples/plan_times.cpp -o plan_times` としてコンパイルし、`./plan_times` で実行できる。`select_plan` だけを測る短い例は[サンプル集の例32](./active_query_selector_samples_v18.md#32-先読みの手数と実行時間を測る)にある。

### G. 多数候補の粗評価

`select_screened` は情報利得を二つの精度で比較する。標本数の設定を $S$、精査候補数を $B$ とする。

1. 与えられた標本枠に対して重みの大きい仮説を個別に残す。軽い仮説は重みを累積して区間に分け、各区間から1個を引く。同じ段階の全質問で標本を共有し、質問ごとに別の標本を引くと生じる比較の揺れを減らす。
2. まず質問を粗評価し、有望なものをヒープに残す。 $4\le S$、 $2S<M$、 $\lfloor Q/4\rfloor>B$ がすべて成立するときは、初回に $\lfloor S/2\rfloor$ 個の標本を使い、上位 $\lfloor Q/4\rfloor$ 問だけを新たな $2S$ 個の共通標本で再評価する。床記号 $\lfloor x\rfloor$ は小数部分の切り捨てを表す。粗評価全体でのモデル予測は $QS$ 回以下に収まる。
3. 上位 $B$ 問を全有効仮説で再評価する。精査が1件でも完了したら、精査済みの値どうしで比較する。精査前に期限が来れば、すでに粗評価が完了している候補を返せる場合があり、このとき `approximate()` が真になる。

密な予測を使う場合の目安は、標本生成・粗評価・候補整理・精査を合わせて $O(M+QSK+Q\log Q+BMK)$。標本数を増やすと粗評価の精度に、精査候補数を増やすと粗評価の順位違いを拾える範囲に影響する。どちらを増やすかは、通常の `select` と同じ入力で選択・利得・所要時間を比較して決められる。

`select_screened_plan` で2問以上を計画するときは、精査する候補数を手数以上にしてから絞り込む。残った質問は元の列の順序に戻し、その中で `select_plan` を実行する。返却時には添字を元の列の位置に変換する。残す候補数を $F$ とすれば、探索部分の目安は $O((FK)^D M)$。1問の情報利得だけで落とした組み合わせは評価できない。手数1では `select_screened` と同じ処理になる。

### H. 重み更新と時間切れ

`observe` は該当回答の確率を対数尤度に変換し、`observe_log_likelihood` と同じ更新に進む。二値で回答0なら `log1p(-p)` を使い、回答1の確率が極小でも精度を保つ。更新では、まず可能な仮説について観測の対数尤度を集める。全て不可能なら失敗を返し、全て同じ有限値なら確率の比が変わらないので更新を完了できる。

一般の場合は対数重みに観測の寄与を加え、最大の対数重みを基準にしてから指数を取り、合計で割る。「モデル上の確率が厳密に0」の仮説と、「確率が非常に小さく `double` で表示すると0」の仮説を区別するため、後者は新しい証拠で十分に有力になれば再び現れる。選択では現在の正の表示重みを持つ仮説を走査し、観測では必要に応じて対数側に残った仮説も更新する。

時間確認は候補の前後、長い走査の途中、先読みの節点などで行う。実行中のユーザー関数や標準ライブラリの並べ替えは途中で止められないため、期限には余裕を持たせる。未完了の候補は返却値に混ぜない。実戦で確認したい組み合わせは、通常選択なら `best` と `timed_out`、先読みならそこに `turns` と `evaluated`、粗評価付きなら `screened` と `approximate()` である。これらは結果を `std::cerr` に1回渡すとまとめて読める。
