# McmcEstimator ステップバイステップガイド

**C++20 ｜ `mcmc_estimator_v17.hpp` ｜ 実習44本 ｜ 第8部に一つずつ動かせる関数別の実行例21本**

配送の明細を三つ手に入れました。距離0の便は100円、距離1の便は120円、距離2の便は140円です。料金表は見せてもらえません。距離3なら、いくらになるでしょうか。

「最初に100円かかり、距離が1増えるごとに20円加わる」と考えれば、答えは160円です。このとき、明細から**料金の決まり方を推定する**作業と、決まり方を使って**次の料金を予測する**作業を順番に行いました。

この本では、この二つをコードにします。やがて同じ距離でも料金が少し違う、料金の式が何種類かある、新しい明細が一件ずつ届く、といった条件を扱います。最後は、複数の見積もりがあり得る中で「どの行動を選べば得をするか」まで考えます。

**自分で関数を書くときは第8部へ。** ソルバー側の呼び出し順は疑似コードで、関数の実装と登録方法は単独で動くC++の例で確認できます。入力からの予測はC01、行ごとの採点はC02、`prior` の設計はC03です。ページ内検索では、番号に半角ピリオド `.` を付けると見出しに移れます。

## 最初に決めること

### このライブラリで解く問題

次の表で、料金の例を自分の問題の言葉に置き換えてみてください。

| 自分に尋ねること | 料金の例 | コードでの名前 |
|---|---|---|
| その回に分かっていた条件は何か | 走った距離 | 入力 `input` |
| 実際に何が起きたか | 請求された料金 | 観測値 `value` |
| どの回にも共通する未知のものは何か | 距離あたりの単価と基本料金 | 状態 `state` |
| 未知の値を仮に決めたら、何が起きるはずか | 単価に距離を掛け、基本料金を加えた金額 | 予測 `predict` |
| どれくらいの食い違いまで自然か | 1円のずれは普通、50円は大きい | 尺度 `scale` や損失 `loss` |
| 最後に何を答えるのか | 基本料金、将来の請求額、注文を受けるかの判断 | 推定・予測・意思決定 |

一つの仮説を決めると結果を再現でき、観測との食い違いを数字にできることが出発点です。未知なのは係数でも、装置の種類でも、順位を表す順列でも構いません。式を微分する必要はありません。シミュレーションで結果が出る問題にも使えます。

### いつ使うとよいか

| 問題の状況 | 最初に検討する方法 | この本で役に立つ箇所 |
|---|---|---|
| 数件の式を手で解ける。候補も全て試せる | 直接計算や全列挙で基準の答えを作る | 01、06B、33の検算 |
| 実数係数の一次式で通常の二乗誤差だけを最小にしたい | 最小二乗法で解ける。未知値や観測の組み立てを学ぶ短い題材にもなる | 01〜04 |
| 整数と実数が混ざる、式が途中で切り替わる、シミュレーションが入る | 仮の状態を一組作り、観測をどれだけ説明できるか採点する | 07、08、20、24〜28 |
| 答えを一組に決めると危険。確率や平均費用を知りたい | 複数の仮説をどれくらい重視するかを決め、標本で平均する | 21〜23B、33 |
| 同じ未知値に新しい情報が届く | これまでの計算状態を持ち、観測を追加する | 09〜13、22、33 |
| 隠れた状態そのものが時間ごとに変わる | 時刻や変化則を入力に入れる。時系列全体を状態にするか、粒子フィルタなどの逐次推定も検討する | 13、24 |
| 必ず最適だと証明したい | 列挙、動的計画法、厳密な最適化ができる構造を探す | この手法の答えは予算内の近似 |

**測り方によって、決められないものがあります。** 距離1の請求額120円だけなら、基本料金100円・単価20円も、基本料金90円・単価30円も同じ明細を説明します。しかし距離3の予測は160円と180円です。探索時間を増やしても、この情報の違いは埋まりません。異なる距離の明細を得る、信頼できる事前情報を使う、または幅を含めて答える方法があります。

### 読む順番と到達点

最初は01と02の二本で十分です。次に04で測定誤差を加えます。最初から数式や全設定を覚える必要はありません。各部の冒頭にある問いに答えられたら次へ進み、条件が合うときに個別の実習へ戻れます。

| 目的 | 読む順番 |
|---|---|
| 最初の一回を動かす | 01 → 02 → 04。出力の理由を手で確認する |
| 自分で問題を設計する | 01 → 02 → 04 → 06 → 08 → 第1部の設計練習 |
| 自分で書く関数の役割と実装を調べる | 第8部の索引 → C00の手計算 → 該当する関数。事前分布を設計するならC03 |
| ターンごとに使う | 09 → 10 → 11 → 11B → 11C → 12 → 13 |
| 観測の種類を選ぶ | 標準偏差なら14〜16、成功率なら17、件数なら18、欠測なら19、時系列なら24 |
| 平均や確率を答える | 06B → 21 → 21B → 22 → 23 → 23B → 33 |
| 形に制約がある状態を扱う | 26〜28のうち該当するものを選ぶ |
| 中断や提案の仕組みまで把握する | 09、11B、21 → 29〜32 → 巻末の仕組みとAPI仕様 |

**実習の使い方**　第1部から第7部の実習は、一つずつ単独でビルドできます。最初の一回はそのまま動かし、次は一つだけ値を替え、実行前に結果を予想します。末尾に英字の付いた実習は、同じ考え方を別の角度から確かめる課題です。ページ内検索で「実習」、二桁の番号と必要なら英字、半角ピリオドの順に続けて入力すると、見出しに直接移れます。巻末には公開APIの使い分けと注意点をまとめました。

### この本で使う数式

- $x$ は入力、 $y$ は測定結果です。添字は順番を示します。測定の列での $x_ {2}$ は2回目の入力です。一回の入力が複数の値を持つ03では、同じ記号で2番目の成分を示します。
- $f(x)$ は「入力 $x$ を与えたときに式が返す値」です。 $f(x)=2x+1$ なら $f(3)=7$ です。
- $\sum$ は指定した範囲の値を全て足す記号です。例えば $\sum_ {i=1}^{3}y_ {i}$ は $y_ {1}+y_ {2}+y_ {3}$ です。
- $\log$ は自然対数、 $\exp$ はそれを元に戻す指数関数です。C++では `std::log` と `std::exp` を使います。これらが必要になる理由は06で扱います。
- 平均は合計を個数で割った値です。分散は平均からのずれを二乗して集計した量です。分散の平方根が標準偏差で、測った値と同じ単位に戻ります。分母が目的によって変わる理由は14と21で扱います。

### 実行の準備

GCCとlibstdc++を使います。第1部から第7部では、実習ごとにC++全体を `demo.cpp` に保存し、ヘッダと同じフォルダで次を実行してください。

```bash
g++ -std=c++20 -O2 demo.cpp -o demo
./demo
```

付属一式を使う場合は、ルートで `g++ -std=c++20 -O2 -I. examples/step/step_01_v17.cpp -o demo` としても動きます。全ての例で入力をコード内に用意しています。真の係数を使って練習データを作ることがありますが、推定関数には観測記録だけを渡します。

出力は実行の一例です。まず桁と値の並びを確認してください。探索は近似計算です。実時間の指定、乱数、コンパイラや標準ライブラリの違いで値は変わり得ます。

### 途中で迷ったときの用語

| 用語 | この本での意味 |
|---|---|
| 測定・観測 | 実際に得られた記録。入力条件も一緒に保存する |
| パラメータ | 全体をうまく説明するように決めたい未知の値 |
| 状態・候補 | パラメータ一式の仮の値。手元で採用中の状態から次の候補を試す |
| モデル | 候補が与えられたときに結果を予測し、観測とどれほど合うか評価する仕組み |
| 残差・損失 | 残差は予測との差、損失はその差や結果の起こりやすさから決めた点数 |
| 推定・予測 | 推定で未知の量を求め、予測で指定された条件の結果を求める |
| 事前項 | 今回の観測とは別に知っている傾向や制約を表す点数 |
| 標本 | 仮説の分布から取り出した一組の状態。第4部から使う |

## 第1部　何を推定するかを決める

**この部でできるようになること**　問題文のどの値を観測行へ入れ、どの値を未知変数として一度だけ登録するかを決めます。01で倍率を一つ、02で切片を加え、04から測定の誤差を扱います。

最初に読むプログラムは、次の順です。

| 順番 | 紙の上で決めること | C++で探す名前 |
|---|---|---|
| 1 | 何を測ったか | `rows` |
| 2 | どの値を探すか。どこからどこまで動けるか | `Parameters` |
| 3 | 候補を決めたら何が表示されるか | `predict` |
| 4 | 予測と実測の食い違いをどう数えるか | `make_observation_model` |
| 5 | どの状態と記録を持ち続けるか | `make_numeric_session` |
| 6 | どれだけ計算し、どの結果を使うか | `solve`、`Budget`、`state` |

### 実習01. 倍率を一つ求める

冒頭の料金の例をもう少し単純にして、基本料金を0とします。距離を1、2、3、料金を2、4、6とします。入力を $x$、表示を $y$、全ての測定に共通する倍率を $a$ とします。式は $y=ax$ です。入力と表示は測定済みなので、探す値は $a$ だけです。

**候補を手で採点してみます。** 表示の予測と実測の差を二乗し、3件を足して半分にします。

$$E(a)=\frac{(2-a)^2+(4-2a)^2+(6-3a)^2}{2}$$

| 候補 | 三つの予測 | 評価値 |
|---|---|---:|
| $a=0$ | 0、0、0 | 28 |
| $a=1$ | 1、2、3 | 7 |
| $a=2$ | 2、4、6 | 0 |

二乗すると正負のずれが打ち消し合いません。既定の設定では、ライブラリがこの採点を引き受けます。自分で書くのは、一つの入力と候補を受け取って表示を計算する `predict` です。

**コード**　`step_01_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    std::vector<Row> rows{{1, 2}, {2, 4}, {3, 6}}; // {入力x, 観測y}

    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10); // aの初期値、下限、上限

    auto predict = [ai](const double& x, const McmcState& s) {
        return s.real[ai] * x; // 候補aなら何が観測されるか
    };

    auto model = Solver::make_observation_model(std::move(rows), predict);

    auto session = Solver::make_numeric_session(p, std::move(model));

    const auto result = session.solve(Solver::Budget::for_steps(20'000));
    if (!result.state) return 1; // 候補がなければ読み出さない
    std::cout << result.state->real[ai] << '\n'; // 推定したa。2付近
}
```

**出力例**

```text
2
```

**コードを上から読む**

1. `Row` は入力と表示の一組です。`{1, 2}` は入力1で表示2の測定です。
2. `p.real(0, -10, 10)` は初期値0、下限−10、上限10の実数を登録します。戻り値 `ai` は配列の添字です。
3. `McmcState` は仮の係数一組です。候補ごとの値を `s.real[ai]` から読みます。`[ai]` は添字をラムダにコピーするC++の記法です。
4. `make_observation_model` が行と予測関数をまとめます。`std::move(rows)` で行の所有権を渡した後はモデル側から読みます。
5. `make_numeric_session` で計算を続けられるオブジェクトを作ります。`solve` は候補の変更を最大20,000回試み、評価値が最も小さかった候補を返します。
6. `result.state` は空の可能性があります。存在を確認してから `->real[ai]` を読みます。`result.energy` はその候補の評価値です。

**試す**　上限を1にすると、許される中では1に近い値が選ばれます。回数を増やしても範囲外の2は返りません。

**C++の記法で止まったら**

| 記法 | この例での意味 |
|---|---|
| `using Solver = McmcEstimator<>;` | 標準の状態を使う推定器の型に短い名前を付ける。ほかの実習では `S` と書くこともある |
| `Solver::Observation<double>` | 一つの入力が実数である測定記録。`std::vector<Row>` が測定記録の並び |
| `const auto ai` | 登録先の番号を保存する。倍率自体の値は状態によって変わる |
| `[ai](...) { ... }` | 関数をその場で作り、関数が後で使う番号をコピーして持たせる |
| `const McmcState& s` | 現在採点する候補をコピーせず、読み取り専用で借りる |
| `std::move(rows)` | ベクトルの中身を渡せるようにする。渡した後の記録はモデル側から読む |
| `if (!result.state)` | 有効な係数をまだ返せない場合を処理する。存在するときだけ `*` や `->` で中を見る |
| `20'000` | 桁区切りの付いた整数。20000と同じ |

**一つの行を追う**　仮に倍率が1.5なら、入力2の予測は3です。実際の表示4との差は1です。この一行が評価値へ加える量は0.5です。同じ倍率を使って残りの行も採点し、全体で比べます。`predict` の役割は、候補が与えられたときの表示を一つ求めることです。

### 実習02. 切片を加える

01の装置に一定のずれ $b$ があり、表示が $ax+b$ になるとします。入力0でも表示は1です。未知の値が増えたら、宣言、予測式、出力の3か所をそろえます。

**コード**　`step_02_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    std::vector<Row> rows{{0, 1}, {1, 3}, {2, 5}, {3, 7}};

    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10);
    const auto bi = p.real(0, -10, 10); // 追加　切片b

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    auto model = Solver::make_observation_model(std::move(rows), predict);

    auto session = Solver::make_numeric_session(p, std::move(model));

    const auto result = session.solve(Solver::Budget::for_steps(30'000));
    if (!result.state) return 1;
    std::cout << result.state->real[ai] << ' ' << result.state->real[bi] << '\n';
}
```

**出力例**

```text
2.00044 0.998879
```

出力は傾き、切片の順です。入力0の行から切片が約1、入力が1増えるごとに表示が2増えることから傾きが約2と読めます。ここで求めた係数を使えば、入力4の予測は約9です。

**試す**　入力1、表示3の行だけにすると、 $a+b=3$ を満たす組が多数あります。同じ入力を繰り返すだけでは二つの係数を区別できません。この性質は06で使います。

### 実習03. 三つの入力で四つの係数を推定する

02の入力を配列にします。三つの入力成分を $x_ {1},x_ {2},x_ {3}$ とし、対応する倍率三つと切片一つを共有します。この形を本書では `affine3` と呼びます。

$$y=a_ {1}x_ {1}+a_ {2}x_ {2}+a_ {3}x_ {3}+b$$

**コード**　`step_03_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Input = std::array<double, 3>; // 既知の入力を三つまとめる
using Row = Solver::Observation<Input>;

int main() {
    std::vector<Row> rows;
    for (double x1 : {-1.0, 0.0, 1.0})
        for (double x2 : {-1.0, 0.0, 1.0})
            for (double x3 : {-1.0, 0.0, 1.0})
                rows.push_back({{x1, x2, x3}, 2 * x1 - 3 * x2 + 0.5 * x3 + 1});
    // 上は確認用データ。実利用では{{x1,x2,x3},観測y}をここに入れる。
    Solver::Parameters p;
    const std::array<std::size_t, 3> ai{
        p.real(0, -10, 10), p.real(0, -10, 10), p.real(0, -10, 10)};
    const auto bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const Input& x, const McmcState& s) {
        return s.real[ai[0]] * x[0] + s.real[ai[1]] * x[1]
             + s.real[ai[2]] * x[2] + s.real[bi];
    };

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict));

    const auto result = session.solve(Solver::Budget::for_steps(60'000));
    if (!result.state) return 1;
    for (auto i : ai) std::cout << result.state->real[i] << ' ';

    std::cout << result.state->real[bi] << '\n'; // a1,a2,a3,b
}
```

**出力例**

```text
2.00022 -2.99942 0.500007 1.00066
```

出力は $a_ {1},a_ {2},a_ {3},b$ の順です。コードの `x[0]` が式の $x_ {1}$ に対応します。一方、`ai[0]` は最初の倍率を保存した場所です。

例では各入力を−1、0、1に変え、27通りを測定します。実測値を使うときはデータ生成の三重ループだけを置き換えます。二つの入力列がいつも等しい場合、対応する二つの倍率は和しか決まりません。

### 実習04. 信頼できる測定を強く反映する

02の測定値を少しずらします。予測と測定との差を「この測定では普通どれくらいずれるか」で割ってから、二乗します。標準偏差を $\sigma$ とすると、一行の損失は次の形です。全候補に共通の定数は省きます。

$$\ell=\frac{(y-(ax+b))^2}{2\sigma^2}+\log\sigma$$

`Row` の第3要素 `scale` が標準偏差、第4要素 `weight` が損失に掛ける重みです。どちらも省略時は1です。

**コード**　`step_04_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    // {x,y,既知の標準偏差,重み}。重みを省略すれば1。
    std::vector<Row> rows{{0, 1.2, 0.2}, {1, 2.9, 0.2}, {2, 5.0, 0.4},
                          {3, 7.1, 0.2}, {4, 8.8, 0.2}, {2, 999, 0.2, 0}};
    // 最後の行は使用しない測定。weight=0ならモデルは予測と損失を省く。
    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi]; // 予測に乱数を加えない
    };

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict));

    const auto r = session.solve(Solver::Budget::for_steps(30'000));
    if (!r.state) return 1;
    std::cout << r.state->real[ai] << ' ' << r.state->real[bi] << '\n';
}
```

**出力例**

```text
1.94003 1.11995
```

出力は傾き、切片です。測定が直線からずれているので、ちょうど2と1にはなりません。同じ残差でも標準偏差0.4の行の二乗項は0.2の行の4分の1です。

最後の999は故障と判明した測定です。重み0の行は残りますが、観測モデルはその行の予測も損失も計算しません。独自損失でも行の重みはモデルが掛けます。重み付きの一行損失を自分で返すと、重みが二度掛かります。

**使い分け**　測定の精度が分かるなら `scale` で表します。さらに同じ精度差を `weight` に反映すると、意図より強く効きます。どの測定が故障か分からない場合は05へ進みます。

### 実習04B. 観測一行の採点と呼び出し回数を自分で検算する

「重みを掛けるのは誰か」を小さな数で確かめます。倍率を1に固定し、各行の損失を実測値と予測値の差の絶対値にします。さらに、モデル全体で一度だけ $5\lvert a\rvert$ を加えます。これが `prior` です。どんな情報をここへ入れるかは06で学びます。

| 行 | 入力 | 実測値 | 重み | 合計へ加える値 |
|---|---:|---:|---:|---:|
| 1 | 1 | 7 | 0.5 | 3 |
| 2 | 2 | 3 | 3 | 3 |
| 3 | 3 | 999 | 0 | 0 |

合計は5と3と3で11です。何回 `predict` が呼ばれるかも予想してください。`std::istringstream` はプログラム中の文字列を標準入力と同じように読めるC++の型です。ここでは文字列の先頭の二つの数が行数と倍率です。

**コード**　`step_04b_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    // 練習用の数値をこの文字列から順に読む。
    std::istringstream input("3 1 1 7 0.5 2 3 3 3 999 0");
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;
    // [入力] 先頭で行数と検査する係数を取り、各行には x、y、非負の重みを入れる。
    int n;
    double a;
    if (!(input >> n >> a)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) input >> r.input >> r.value >> r.weight;

    int predictions = 0, losses = 0;
    auto predict = [&](double x, const McmcState& s) {
        ++predictions;
        return s.real[0] * x;
    };

    // [採点] weight はモデルが一度だけ掛ける。ここで掛けない。0の行は予測も損失も呼ばれない。
    auto loss = [&](const McmcState&, const Row& r, double y) {
        ++losses;
        return std::abs(r.value - y);
    };

    // [事前項] a=1 なら常に5を一度だけ加える。観測数には比例しない。
    auto prior = [](const McmcState& s) {
        return 5.0 * std::abs(s.real[0]);
    };

    auto model = S::make_observation_model(std::move(rows), predict, loss, prior);
    // [確認] 先頭の実数だけを持つ候補を自作し、探索前にモデルを直接呼ぶ。
    const McmcState candidate{{a}, {}};
    const double energy = model(candidate);
    std::cout << energy << ' ' << model.size() << ' '
              << predictions << ' ' << losses << '\n';
}
```

**出力例**

```text
11 3 2 2
```

**答え合わせ**　11が総評価値、3が保存行数、残りの2と2が予測と損失の呼び出し回数です。0を含む全行を保持し、重み0の行だけ計算を省きました。呼び出し回数を数えても、返す予測値や損失は呼び出し順で変わらないようにします。

**試す**　最後の重みを1にすると、行の誤差996が加わり、評価値は1,007、呼び出し回数は両方3になります。探索を始める前に `model(candidate)` を一度試すだけで、単位や重みの間違いを発見できます。

### 実習05. ときどき大きく外れる測定に対処する

04と同じ一次式を使います。入力2に対する表示が5付近のはずなのに、ある測定で25になりました。この行を削除してよい根拠がないときは、`Huber` で極端なずれの影響を抑えられます。

**コード**　`step_05_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    std::vector<Row> rows{{0, 1, 0.2}, {1, 3, 0.2}, {2, 5, 0.2},
                          {3, 7, 0.2}, {4, 9, 0.2}, {2, 25, 0.2}}; // 最後が外れ値

    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    auto model = Solver::make_observation_model(
        std::move(rows), predict, Solver::Huber{1.345}); // 損失だけ変更

    auto session = Solver::make_numeric_session(p, std::move(model));

    const auto r = session.solve(Solver::Budget::for_steps(30'000));
    if (!r.state) return 1;
    std::cout << r.state->real[ai] << ' ' << r.state->real[bi] << '\n';
}
```

**出力例**

```text
1.99998 1.05386
```

先頭から傾き、切片です。直線の中心付近に外れ値を置いたので、切片は少し上がります。標準偏差0.2に対して残差20は100倍です。正規損失の二乗項は5,000ですが、Huberの対応する項は約134です。

標準化したずれの絶対値を $z$ とすると、しきい値 $h=1.345$ までは $z^2/2$、それより外は $h(z-h/2)$ を使います。しきい値を大きくすると、より広い範囲で二乗のまま評価します。しきい値は固定して使います。

### 確率が点数になるまで

同じ装置で別々に試験して成功が二回続いたとします。装置の状態を決めると成功確率は毎回0.8で、試験結果は独立とします。二回とも成功する確率は $0.8\cdot0.8=0.64$ です。成功率0.2の候補なら $0.2\cdot0.2=0.04$ です。観測した記録をどちらの候補が起こしやすいか比べるこの見方を**尤度**と呼びます。

値が大きいほど自然な量を、小さいほどよい点数へ変えるために、負の自然対数を取ります。0.64は約0.45点、0.04は約3.22点です。試験がたくさんあると小さな確率の積をそのまま扱うのは難しくなります。対数を取ると足し算で計算できます。

連続量では、ちょうどその値を取る確率の代わりに、値の近くに結果がどれくらい集まるかを表す**密度**を使います。密度は1を超えることがあります。04の正規損失は密度の負の対数から、比較に共通な定数を省いたものです。したがって負の評価値も正しい場合があります。

### 実習06. 測定だけで決まらない値に事前知識を使う

この実習は `prior` の初めての実装です。幅の決め方、禁止条件、種類別の確率、二つの未知量に関係がある場合の設計は第8部のC03にまとまっています。

02の測定を、入力0、表示1の一件だけにします。どんな傾きでも予測は $b$ です。そこで、同型の装置から「傾きは2付近、標準偏差は0.5程度」と分かっているとします。さらに装置の仕様上、 $a\geq b$ が必要です。

| 情報 | 実装する場所 | この例での役割 |
|---|---|---|
| 探索を始める値 | `p.real` の第1引数 | 最初は傾き2、切片0 |
| 通常の測定 | `rows` と `Gaussian` | 切片を1付近へ寄せる |
| 傾きの傾向 | `prior` の有限な損失 | 2から離れるほど点を加える |
| 破れない制約 | `prior` の正の無限大 | 傾きが切片を下回る組を除く |

**コード**　`step_06_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    std::vector<Row> rows{{0, 1, 0.2}}; // これだけではaは分からない

    Solver::Parameters p;
    const auto ai = p.real(2, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    auto prior = [ai, bi](const McmcState& s) {
        // 今回の装置ではa>=bが必要。初期値a=2,b=0はこれを満たす。
        if (s.real[ai] < s.real[bi]) return std::numeric_limits<double>::infinity();
        // 傾きの中心を2、標準偏差を0.5とする。
        return Solver::gaussian_loss(s.real[ai], 2.0, 0.5);
    };

    auto model = Solver::make_observation_model(
        std::move(rows), predict, Solver::Gaussian{}, prior);

    auto session = Solver::make_numeric_session(p, std::move(model));

    const auto r = session.solve(Solver::Budget::for_steps(30'000));
    if (!r.state) return 1;
    std::cout << r.state->real[ai] << ' ' << r.state->real[bi] << '\n';
}
```

**出力例**

```text
1.9999 1.00015
```

出力は傾き約2、切片約1です。`prior` は一候補の全評価につき一度、各行の損失を足す前に呼ばれます。標準の `Gaussian{}` が第3引数、`prior` が第4引数です。事前項に観測行を用意する必要はありません。

**0.5倍した二乗を使う理由**　中心からのずれを標準偏差で割り、 $z=(a-2)/0.5$ とします。正規分布の密度は $\exp(-z^2/2)$ に比例します。負の自然対数を取ると、候補で変わる部分は $z^2/2$ になります。`gaussian_loss` は幅の対数も加えます。幅が固定なら全候補でその部分は共通です。

| 傾き | 標準化したずれ | 中心と比べて増える損失 |
|---:|---:|---:|
| 2.0 | 0 | 0 |
| 2.5 | 1 | 0.5 |
| 3.0 | 2 | 2 |

**試す**　制約を残して、`gaussian_loss` を返す行を `return 0.0;` に替えます。傾きが切片以上なら、どの傾きでも観測の損失は同じです。初期値を2にしても、推定の途中で2を優先する根拠は残りません。3種類以上のカテゴリや成否の事前情報には、次の考え方を使えます。

### 実習06B. 出荷比率と試験結果から種類を絞る

工場で作る装置の80%はA、20%はBです。ある装置に試験を一度行い、成功しました。Aなら成功率25%、Bなら75%です。この装置がAである確率を求めます。

| 種類 | 出荷比率 | 成功の確率 | この種類で、かつ成功する確率 |
|---|---:|---:|---:|
| A | 0.80 | 0.25 | 0.20 |
| B | 0.20 | 0.75 | 0.15 |

成功した装置に絞ると、Aの割合は $0.20/(0.20+0.15)=4/7$ です。コードではAを0、Bを1とします。`bernoulli_loss` の第2引数は「値1の確率」です。種類の事前項には0.2を、試験の損失には種類に応じた成功率を渡します。

**コード**　`step_06b_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    using Solver = McmcEstimator<>;
    using Rates = std::array<double, 2>;
    using Row = Solver::Observation<Rates>;

    Solver::Parameters p;
    const auto type = p.category(0, 2); // 0 が A、1 が B

    auto predict = [type](const Rates& rates, const McmcState& s) {
        return rates[static_cast<std::size_t>(s.discrete[type])];
    };
    auto loss = [](const McmcState&, const Row& row, double success) {
        return Solver::bernoulli_loss(row.value, success);
    };
    auto prior = [type](const McmcState& s) {
        return Solver::bernoulli_loss(s.discrete[type], 0.2);
    };

    // A なら成功率 0.25、B なら 0.75。今回の観測は成功 1 回。
    std::vector<Row> rows{{{0.25, 0.75}, 1}};
    auto model = Solver::make_observation_model(std::move(rows), predict, loss, prior);

    // 候補が二つだけなので、両方の評価値を直接比べられる。
    auto a = p.initial();
    auto b = a;
    b.discrete[type] = 1;
    const double ea = model(a);
    const double eb = model(b);
    const double lo = std::min(ea, eb);
    const double wa = std::exp(lo - ea);
    const double wb = std::exp(lo - eb);
    std::cout << ea << ' ' << eb << ' ' << wa / (wa + wb) << '\n';
}
```

**出力例**

```text
1.60944 1.89712 0.571429
```

出力はAの評価値、Bの評価値、Aの確率です。確率を掛け合わせる代わりに負の対数を足せるのは、 $-\log(pq)=-\log p-\log q$ だからです。指数関数で戻す前に小さい方の評価値を引いても、両者の比は変わりません。

この例では全候補を数えられるので、`model(a)` と `model(b)` だけで計算しました。試験が増えても出荷比率は装置一台について一度だけ使います。候補が多い問題で、標本から割合を求める方法を21、28で試します。

### 実習07. 係数だけを整数にする

03の装置が整数の設定しか受け付けないとします。`p.integer` で登録し、`s.discrete` から読みます。三つの入力と表示は引き続き実数です。

**コード**　`step_07_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Input = std::array<double, 3>;
using Row = Solver::Observation<Input>;

int main() {
    std::vector<Row> rows;
    for (double x1 : {-1.0, 0.0, 1.0})
        for (double x2 : {-0.5, 0.0, 0.5})
            for (double x3 : {-0.25, 0.0, 0.25})
                rows.push_back({{x1, x2, x3}, 2 * x1 - 3 * x2 + x3 + 1});

    Solver::Parameters p;
    const std::array<std::size_t, 3> ai{
        p.integer(0, -10, 10), p.integer(0, -10, 10), p.integer(0, -10, 10)};
    const auto bi = p.integer(0, -10, 10); // 四係数が整数。入力と出力は実数のまま。

    auto predict = [ai, bi](const Input& x, const McmcState& s) {
        return static_cast<double>(s.discrete[ai[0]]) * x[0]
             + static_cast<double>(s.discrete[ai[1]]) * x[1]
             + static_cast<double>(s.discrete[ai[2]]) * x[2]
             + static_cast<double>(s.discrete[bi]);
    };

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict));

    const auto r = session.solve(Solver::Budget::for_steps(60'000));
    if (!r.state) return 1;
    for (auto i : ai) std::cout << r.state->discrete[i] << ' ';

    std::cout << r.state->discrete[bi] << '\n'; // 丸め不要の整数
}
```

**出力例**

```text
2 -3 1 1
```

四係数の順で、整数の2、−3、1、1が得られます。小数の入力と掛けるときに `double` へ変換しています。各係数を別々に四捨五入すると、係数どうしで誤差を補い合う組を逃す場合があります。整数の条件を最初に宣言しておけば、採点する候補そのものが整数になります。

### 実習08. 一次式、二次式、正弦のどれかも推定する

02の傾きと切片に、全観測に共通の種類 $t$ を一つ加えます。種類は順序に意味のないラベルなので `category` を使います。

| 内部ID | 外部の種類 | 予測式 |
|---:|---:|---|
| 0 | 1 | $ax+b$ |
| 1 | 2 | $ax^2+b$ |
| 2 | 3 | $a\sin x+b$ |

**コード**　`step_08_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    std::vector<Row> rows;
    for (double x : {-3.0, -2.0, -1.0, 0.0, 1.0, 2.0, 3.0})
        rows.push_back({x, 2 * std::sin(x) + 1}); // 確認用　t=3,a=2,b=1

    Solver::Parameters p;
    const auto ti = p.category(0, 3); // 内部IDは0,1,2。外部のtはID+1。
    const auto ai = p.real(1, -5, 5), bi = p.real(0, -5, 5);

    auto predict = [ti, ai, bi](const double& x, const McmcState& s) {
        const int t = static_cast<int>(s.discrete[ti]) + 1;
        const double feature = t == 1 ? x : t == 2 ? x * x : std::sin(x);
        return s.real[ai] * feature + s.real[bi];
    };

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict));

    const auto r = session.solve(Solver::Budget::for_steps(80'000));
    if (!r.state) return 1;
    std::cout << r.state->discrete[ti] + 1 << ' ' << r.state->real[ai]
              << ' ' << r.state->real[bi] << '\n'; // t,a,b
}
```

**出力例**

```text
3 2.00005 0.999867
```

種類3、倍率2、切片1付近になれば成功です。`std::sin` の引数はラジアンです。`category` と `integer` は同じ `discrete` 配列を使います。関数の種類を観測ごとに登録すると、別の問題になってしまいます。

**試す**　入力を0付近に狭めると、 $\sin x$ と $x$ が似てきます。計算回数を増やす前に、どちらの式かを区別できる入力を測ったか確認しましょう。

### 設計練習　問題文を自分でモデルに直す

宅配の明細に「距離、速達かどうか、料金」が入っています。基本料金と距離あたりの単価は全便共通で、速達には一定の追加料金が掛かります。次の明細の料金を予測するために、何をいくつ登録するでしょうか。

**自分で決めてから答えを見る**　距離と速達フラグをまとめて入力にします。料金が観測値です。未知の実数は三つです。距離を $x$、速達なら1、通常なら0となる値を $u$、単価を $a$、基本料金を $b$、追加料金を $c$ とすると予測式は次の形です。

$$f(x,u)=ax+b+cu$$

| 手順 | 判断 | なぜ必要か |
|---|---|---|
| 1　固定か可変か | $x,u$ は毎回読み、 $a,b,c$ は一度だけ登録 | 明細ごとに別の単価を許すと、新規の便に使う単価が決まらない |
| 2　型と範囲 | 1円単位の料金設定なら整数、実数で求めてよければ実数 | 最終出力の丸めと係数の制約は別の条件 |
| 3　予測 | 03の三入力のうち二つを距離と速達に使う。不要な成分は宣言から外す | 定数に掛かる係数が重なると区別できない |
| 4　誤差 | 通常の誤差は04、まれな大きな例外なら05 | 信頼度の異なる測定を同じ強さで採点しないため |
| 5　事前情報 | 速達料金の目安を別の資料から得ていれば06 | 今の明細をもう一度使って事前情報を作ると二重に数える |
| 6　検算 | 同じ距離で通常と速達を比べる | 料金差から $c$ を直接確認できる |

通常便しか測れていないとき、 $u$ は常に0です。この場合はどんな $c$ でも採点が同じです。速達便だけなら基本料金と追加料金の和だけが分かります。こうした**同じ情報しか得られない候補**を見つけることも設計の一部です。

### 一つの評価式にまとめる

ここまでの実装は、全て次の式のどこかを決めていました。未知値の一組を $\theta$ と書きます。単価や基本料金の入った `state` がこれに当たります。

$$E(\theta)=R(\theta)+\sum_ {i=1}^{N}w_ {i}\ell_ {i}(y_ {i},f(x_ {i},\theta),\theta)$$

$R$ は全体の事前項、 $w_ {i}$ は行の重み、 $\ell_ {i}$ は測定値と予測値から求めた一行の損失です。 `solve` は制限内に評価した中から $E$ が最も小さかった候補を一つ返します。

同じ状態を仮定したとき、各測定が互いに独立なら、各測定の起こりやすさは掛け合わせられます。これに事前の起こりやすさを掛け、負の自然対数を取ると、掛け算が足し算になります。これが、対数を使うと各行の点数を足す形にできる理由です。重みを意図的に変えたり独自の罰を加えたりしたときは、その合計が現実の確率を表すかを確認します。

## 第2部　同じ問題を何度も計算する

**この部でできるようになること**　計算を一度で終えられないとき、再開する処理と、一度だけ行う処理を分けます。ここでは `session` を、観測、現在の候補、最良の候補、乱数、計算の進み具合を持つ入れ物として考えます。

### 候補が一つ変わるまで

01の倍率を少し変えるとしましょう。今が1で次の候補が1.5なら、評価値は7から1.75へ下がります。候補を作る処理が**提案**、実際に移るのが**受理**、今の場所に留まるのが**棄却**です。いずれの場合でも、採否を決め終われば一回の**遷移**です。

単純に良くなる方向へしか動けないと、少し悪くなる場所を越えた先の良い候補にたどり着けないことがあります。そこで探索では、初めのうちは悪化もある程度受け入れ、終わりに近づくほど受け入れにくくします。この調整に使う値を温度と呼び、温度を下げる探索を焼きなまし法と呼びます。

正逆が同じ確率の提案なら、評価値が1大きくなる変更を温度1で受け入れる確率は約37%、温度0.1では約0.0045%です。`solve` が最後に返すのは、それまでに評価した最良の候補です。最後に移動した場所が最良だったとは限りません。

| 呼び出しの目的 | 予算に使うもの | その後も残るもの |
|---|---|---|
| 毎回同じ回数だけ試す | `for_steps` | 継続中の鎖、最良候補、乱数 |
| ある時間だけ使う | `for_us` | 同じ条件・段階なら評価途中の情報も残る |
| ほかの処理と締め切りを共有する | `until` | 回数上限も併用可能 |

### 実習09. 制限時間を決め、結果を取り出す

02の式を20ミリ秒だけ探索します。時間指定の `Budget` は作成した瞬間から時間が進みます。入力処理や重い準備が終わってから作りましょう。

**コード**　`step_09_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    std::vector<Row> rows{{0, 1}, {1, 3}, {2, 5}, {3, 7}};

    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict));
    // 実行直前に期限を作る。20,000マイクロ秒=20ミリ秒。
    const auto r = session.solve(Solver::Budget::for_us(20'000));
    if (!r.state) return 1;
    std::cout << r.state->real[ai] << ' ' << r.state->real[bi] << ' '
              << r.report.has_estimate << ' ' << r.report.synchronized << '\n';
    // 共通の絶対期限と遷移数上限も併用できる。残ったSessionを再利用。
    const auto end = Solver::Clock::now() + std::chrono::milliseconds(10);
    const auto more = session.solve(Solver::Budget::until(end, 10'000));

    std::cout << (more.report.steps <= 10'000) << '\n';
}
```

**出力例**

```text
2.00063 0.9989 1 1
1
```

1行目は傾き、切片、有限候補の有無、同期の完了です。2行目の1は、追加の10ミリ秒で完了した遷移数が上限10,000を超えなかったことを表します。時間に応じて係数は変動します。

| 調べるもの | 値の読み方 |
|---|---|
| `r.state` | 空なら係数を読まない。`r.report.has_estimate` でも確認できる |
| `r.report.synchronized` | 現在の目的関数で保持候補の評価が完了しているか。統計的な収束は表さない |
| `r.report.steps` | 今回完了した遷移の数。候補を棄却した遷移も含む |
| `r.report.elapsed_us` | 呼び出しで使った時間の目安。単位はマイクロ秒 |

初回の評価だけで期限が来ることがあります。制限時間には出力の余裕も残します。一行の計算が重ければ、`Param::observation_check_interval` を小さくすると時計を確認する機会が増えます。長い関数を途中で強制終了することはできません。

### 実習10. 同じデータに対する計算を二回に分ける

02と同じ測定に対して、まず10,000回、次に20,000回の遷移を許します。最初に大きく動いて最後に細かく探すための温度の下げ方を、合計30,000回に合わせます。

**コード**　`step_10_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    std::vector<Row> rows{{0, 1}, {1, 3}, {2, 5}, {3, 7}};

    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    Solver::Param param;
    param.seed = 42; // 再現確認用。未知パラメータではない。
    param.cooling_steps = 30'000; // 二回分を通じた冷却の予定

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict), param);

    const auto first = session.solve(Solver::Budget::for_steps(10'000));
    const auto second = session.solve(Solver::Budget::for_steps(20'000));
    if (!first.state || !second.state) return 1;
    std::cout << second.state->real[ai] << ' ' << second.state->real[bi] << ' '
              << (second.energy <= first.energy) << ' ' << second.report.steps << '\n';
}
```

**出力例**

```text
2.00039 0.99857 1 20000
```

出力は二回目の傾き、切片、最良評価値が悪化していないか、二回目だけの完了遷移数です。末尾は `1 20000` です。評価条件が同じなので、前半で得た最良候補は後半でも保持されます。

**試す**　`cooling_steps` の指定を外すと、最初の探索予算から冷却予定が決まります。時間で分けるときは、全体の冷却終了時刻を `cooling_deadline` に、今回打ち切る時刻を `Budget::until` に渡せます。前者は温度の予定、後者は実行の上限です。

### 実習11. 追加で届いた観測だけを登録する

02の4件が、最初のターンに2件、次のターンに2件届くとします。`session` をターンの外で作り、新着分だけを `add_observations` へ渡します。

**コード**　`step_11_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::vector<Row>{{0, 1}, {1, 3}}, predict));

    const auto first = session.solve(Solver::Budget::for_steps(20'000));
    if (!first.state) return 1;
    const auto revision = session.revision();

    // 第2ターン: 新しく得た行だけを渡す。過去の行をもう一度渡さない。
    session.add_observations(std::vector<Row>{{2, 5}, {3, 7}});

    std::cout << (session.best().state == nullptr) << ' ';
    const auto next = session.solve(Solver::Budget::for_steps(20'000));
    if (!next.state) return 1;
    std::cout << next.state->real[ai] << ' ' << next.state->real[bi] << ' '
              << (next.revision != revision) << '\n';
}
```

**出力例**

```text
1 1.99996 1.00058 1
```

最初の1は、追加直後に `best().state` が空になっていることを表します。その後に傾き、切片、更新番号が変わったかが続きます。前の結果 `first` はコピーを持ちますが、2件の観測だけで選んだ結果です。

**なぜ再評価が必要か**　新しい測定で、それまで同点だった二つの候補に差が付くことがあります。保持していた候補を新条件で採点し直すのは次の `solve` や `sample` の中です。新着分だけを渡しても、以降に新しく作る候補には通常、全観測を使います。

### 実習11B. 時間がなくても観測を二重登録しない

入力1で表示2の測定を使って倍率を求めた後、入力2で表示6が届きます。追加直後に計算できなかった場面を、予算0で再現します。ここでは `solve_view` と `best` の組み合わせも使います。

**コード**　`step_11b_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    using Solver = McmcEstimator<>;
    using Row = Solver::Observation<double>;
    Solver::Parameters p;
    const auto a = p.real(0, -5, 5);
    auto predict = [a](double x, const McmcState& s) {
        return s.real[a] * x;
    };

    auto model = Solver::make_observation_model(std::vector<Row>{{1, 2}}, predict);
    auto fit = Solver::make_numeric_session(p, std::move(model));
    const auto first = fit.solve(Solver::Budget::for_steps(10'000));
    if (!first.state) return 1;

    // 新しい測定を一度だけ追加する。
    fit.add_observations({{2, 6}});
    const auto waiting = fit.solve_view(Solver::Budget::for_steps(0));
    std::cout << waiting.synchronized << ' ' << waiting.has_estimate << '\n';

    // 時間を追加する。測定はすでに登録済み。
    const auto done = fit.solve_view(Solver::Budget::for_steps(10'000));
    const auto best = fit.best();
    if (!best.state) return 1;

    std::cout << done.synchronized << ' ' << fit.model().size() << ' '
              << first.state->real[a] << ' ' << best.state->real[a] << '\n';
}
```

**出力例**

```text
0 0
1 2 1.99997 2.79994
```

まず `0 0` です。新条件での再評価が終わらず、利用できる候補もまだありません。次は同期済みの1、観測件数2、追加前の倍率約2、追加後の倍率約2.8です。

なぜ最後が2.8でしょうか。二つの測定で最小にしたい量は $(2-a)^2+(6-2a)^2$ です。展開して平方完成すると $5(a-2.8)^2+0.8$ になります。同じ新着行を再度渡すと式が変わり、2.8からずれます。

`solve_view` が返すのは `Report` です。状態は `best().state` のポインタから読みます。次の実行や変更を越えて保存する値には、`first` のような所有する結果か、自分でコピーした値を使います。

### 実習11C. 答えがまだないとき、何をすればよいか切り分ける

0から5の範囲で、1未満を禁止した倍率を求めます。使い始めた時点では倍率0なので禁止状態です。最初は予算を0にし、次は同じ開始点で計算時間を与えてみます。ここでは一候補の採点を一つの関数にまとめています。`INFINITY` は、その候補を許さないという印です。

**コード**　`step_11c_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    S::Parameters p;
    const auto a = p.real(0, 0, 5);

    // 値域には0を含めたが、物理的な制約で1未満を禁止する例。
    auto energy = [a](const McmcState& s) -> double {
        if (s.real[a] < 1) return INFINITY;
        return S::gaussian_loss(s.real[a], 3.0, 0.2);
    };
    auto fit = S::make_numeric_session(p, energy);

    // 未評価と、評価した結果が全て禁止状態だった場合を区別する。
    const auto waiting = fit.solve(S::Budget::for_steps(0));
    const auto failed = fit.solve(S::Budget::for_steps(10));
    std::cout << waiting.report.synchronized << ' ' << failed.report.synchronized
              << ' ' << (failed.report.stop == S::Stop::NoFiniteState) << '\n';

    // モデルはそのまま、開始地点だけを実行可能な位置へ移す。
    auto start = p.initial();
    start.real[a] = 2;
    fit.restart({start});
    const auto r = fit.solve(S::Budget::for_steps(10'000));
    if (!r.state) return 1;
    std::cout << r.report.has_estimate << ' ' << r.state->real[a] << '\n';
}
```

**出力例**

```text
0 1 1
1 2.99999
```

| 実行 | 何が起きるか | 次にすること |
|---|---|---|
| 予算0 | 同期がまだ終わっていない。出力の先頭は0 | 同じ条件で予算を追加する |
| 予算10 | 評価は終わったが、保持する全候補が禁止状態。1行目の残りは1、1 | 制約に合う開始点を用意する |
| 倍率2から再開 | 有限候補が得られ、倍率は3付近 | `state` から提出する値を読む |

この違いは時間が短いときほど重要です。最初の状況で毎回作り直すと、初回評価の途中で何度も時間切れになります。二番目の状況では開始点を直す必要があります。`NoFiniteState` は、問題の全範囲が禁止されているという証明にはなりません。

### 実習12. 誤った観測を直し、直近の測定だけを残す

入力2の表示を誤って7と記録し、正しくは5だったと分かりました。`replace_observations` には訂正後に残す全行を渡します。続けて `retain_last(2)` の効果を確認します。

**コード**　`step_12_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::vector<Row>{{0, 1}, {1, 3}, {2, 7}}, predict));
    session.solve(Solver::Budget::for_steps(20'000));
    // x=2の測定を5へ訂正。置換後に残したい全観測を渡す。
    session.replace_observations(std::vector<Row>{{0, 1}, {1, 3}, {2, 5}, {3, 7}});

    std::cout << session.model().size() << ' ';
    session.retain_last(2); // 末尾の{x=2,x=3}だけ残す。二行とも異なるx。

    const auto r = session.solve(Solver::Budget::for_steps(30'000));
    if (!r.state) return 1;
    std::cout << session.model().size() << ' ' << r.state->real[ai]
              << ' ' << r.state->real[bi] << '\n';
}
```

**出力例**

```text
4 2 2.00085 0.997523
```

先頭の4と2が、置換直後と削除後の行数です。後ろは傾きと切片です。最後に残るのは入力2と3の行です。`retain_last` が見るのは登録順で、行の中に入れた時刻ではありません。

一件を直すたびに必ず直近だけへ絞る必要はありません。係数が変わらず古い測定も信頼できるなら、残す方が利用できる情報は増えます。

### 実習13. 全測定で共有する地図を直す

通った道の一覧と所要時間から、距離当たりの時間 $a$ と固定時間 $b$ を求めます。道の長さは既知で、複数の観測が一枚の地図を参照します。

**コード**　`step_13_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Path = std::vector<int>; // 通った辺の番号
using Row = Solver::Observation<Path>;

int main() {
    struct Map { std::vector<double> length; }; // 既知の距離を共有
    std::vector<Row> rows{{{0}, 3}, {{1}, 5}, {{0, 1}, 7}};

    Solver::Parameters p;
    const auto ai = p.real(1, 0.1, 5), bi = p.real(0, -5, 5);

    auto predict = [ai, bi](const Map& map, const Path& path, const McmcState& s) {
        double distance = 0;
        for (int edge : path) distance += map.length[edge];
        return s.real[ai] * distance + s.real[bi];
    };

    auto model = Solver::make_context_model(std::move(rows), Map{{1, 1}}, predict);

    auto session = Solver::make_numeric_session(p, std::move(model));
    session.solve(Solver::Budget::for_steps(20'000));
    // 辺1の登録距離を訂正。本当は最初から2だった場合。
    session.update_model([](auto& data) { data.context().length[1] = 2; });

    const auto r = session.solve(Solver::Budget::for_steps(30'000));
    if (!r.state) return 1;
    std::cout << r.state->real[ai] << ' ' << r.state->real[bi] << ' '
              << session.model().prediction(Path{0, 1}, *r.state) << '\n';
}
```

**出力例**

```text
2.00015 0.999465 6.99992
```

`make_context_model` に地図を渡すと、`predict` の最初の引数が地図になります。辺1の長さを1から2に訂正したので、両方を通る道の距離は3です。出力の最後は $2\cdot3+1=7$ 付近です。

**誤記の訂正か、環境の変化か**　道が最初から長さ2なら全測定に訂正を適用できます。工事で今日から距離が変化したなら、測定日ごとの距離や地図IDを行に持たせます。全測定に同じ新しい地図を適用してよいかは、問題の設定で決まります。

### 設計練習　何を作り直すべきか

朝に3件、昼に2件の明細が届き、夕方に「距離計の読みが全日を通して10%大きかった」と判明しました。昼と夕方に何をすべきでしょうか。

- 昼は新しい2件だけを追加します。追加直後には前提が変わるので、保存した午前の結果は午前の答えです。
- 夕方は、距離そのものを各行に保存していれば補正した全行に置き換えます。共有する換算係数で補正する設計なら `update_model` 内で変更します。
- 明日から別の機械に替わる場合には、過去の明細の意味は変わりません。機械IDや当時の換算係数を各行に持たせます。未知変数の数や意味も変わるなら構築し直します。
- 朝と昼で測定条件が同じまま時間だけを足すなら、前の行を再登録せず続けます。

**処理時間**　測定を増やした直後は保持候補へ追加分を足せる場合があります。それ以降の新候補は通常全ての行で採点します。毎回100件を10,000回採点すれば100万件、1,000件なら1,000万件です。重い行だけを含む入力でも測り、制限を超えそうなら一候補の評価方法から考えます。25では変化した箇所だけを計算します。

### オンライン実行の分岐を決める

| その時点の情報 | してよいこと |
|---|---|
| 期限切れで有限候補をまだ得ていない | 意味が変わっていない範囲で直近の合法な予備解を使うか、問題用の既定行動を選ぶ |
| 再評価中で有限候補が一つある | 現行の測定で採点済みの暫定値を使える。余裕があれば同じ条件で計算を続ける |
| 全候補の評価が揃った | 探索を続けるか、標本を採る。同期の完了は分布の収束を保証しない |

一回分の制限時間があるなら、入力を受け取った時点など問題で定められた起点から期限を作ります。`Budget::until` は絶対時刻を受け取るので、モデルの更新などに使う時間も合計に含められます。出力と判定の余裕を手元で測ってください。

## 第3部　観測の性質に合わせて式を選ぶ

**この部でできるようになること**　表示値がどのように作られたかを考え、`predict` の戻り値の単位と `loss` の組を選びます。迷ったときは、まず観測されたものを一つ書き出してください。

| 実際に記録されているもの | 予測関数が返す量 | 学ぶ節 |
|---|---|---|
| ノイズを含む実数 | 誤差の中心となる実数 | 04、05、14〜16 |
| 成功1、失敗0 | ロジット。または直接損失用の確率 | 06B、17 |
| ある時間に起きた回数 | 観測時間全体での平均件数の対数 | 18 |
| 測れた成分が異なる座標 | 両方の座標。採点で欠測を区別する | 19、19B |
| 作業が全て終わった時刻だけ | 手順を再現して得た終了時刻 | 20 |

**二つの幅を区別する**　`p.real` の第4引数は、一回に候補をどれくらい動かすかの目安です。`row.scale` は、一回の測定の誤差の大きさです。前者は探索の進み方、後者は候補に与える点数に影響します。

### 実習14. 四係数を求めた後、残差から標準偏差を見積もる

03に測定誤差を加えます。全測定の精度が同じで、事前項を使わないとします。このとき、共通の正の標準偏差を何に設定しても、二乗誤差の合計を最小にする係数は同じです。まず係数を求め、次に残差を計算します。

**コード**　`step_14_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Input = std::array<double, 3>;
using Row = Solver::Observation<Input>;

int main() {
    std::mt19937 rng(1);
    std::normal_distribution<double> noise(0, 0.2); // 確認用。推定には真の0.2を渡さない。
    std::vector<Row> rows;
    for (int repeat = 0; repeat < 4; ++repeat)
        for (double x1 : {-1.0, 0.0, 1.0})
            for (double x2 : {-1.0, 0.0, 1.0})
                for (double x3 : {-1.0, 0.0, 1.0})
                    rows.push_back({{x1, x2, x3}, 2 * x1 - 3 * x2 + 0.5 * x3 + 1 + noise(rng)});

    Solver::Parameters p;
    const std::array<std::size_t, 3> ai{p.real(0, -10, 10), p.real(0, -10, 10), p.real(0, -10, 10)};
    const auto bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const Input& x, const McmcState& s) {
        return s.real[ai[0]] * x[0] + s.real[ai[1]] * x[1] + s.real[ai[2]] * x[2] + s.real[bi];
    };
    // scale=weight=1、事前項なし。まず四係数の二乗誤差を小さくする。
    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict));

    const auto r = session.solve(Solver::Budget::for_steps(80'000));
    if (!r.state) return 1;
    const auto& model = session.model();
    double rss = 0;
    for (const auto& row : model.observations()) {
        const double residual = row.value - model.prediction(row.input, *r.state);
        rss += residual * residual;
    }

    // 観測数>0が必要。これはsolveの時間チェックの外で行う集計。
    const double sigma = std::sqrt(rss / static_cast<double>(model.size()));
    for (auto i : ai) std::cout << r.state->real[i] << ' ';

    std::cout << r.state->real[bi] << ' ' << sigma << '\n';
}
```

**出力例**

```text
2.00486 -3.02369 0.542915 0.993029 0.201872
```

出力は四係数と推定した標準偏差です。測定値から予測値を引いた残差を $r_ {i}$、行数を $N$ とします。最後の値は次の計算です。

$$Q=\sum_ {i=1}^{N}r_ {i}^2,\qquad \widehat\sigma=\sqrt{Q/N}$$

例では108件を作り、約0.20を得ます。`noise` の0.2はデータを用意するためだけに使います。`model.observations()` が返した行の参照は、モデルを更新する前に使い切ります。

**分母を選ぶ**　正規誤差で尤度を最大にする分散は $Q/N$ です。独立な平均0の等分散誤差、切片を含む4列が一次独立で、制約の影響がない通常の最小二乗なら、 $N>4$ のとき不偏な分散推定量は $Q/(N-4)$ です。平方根まで不偏という意味ではありません。計算した尺度は `session` へ自動で戻りません。

### 実習15. 四係数と標準偏差を一緒に推定する

14と同じ測定で、今度は標準偏差を5個目の未知変数にします。`predict` は四係数で予測し、`loss` が各候補の標準偏差を使います。

$$E=\frac{Q}{2\sigma^2}+N\log\sigma$$

第1項だけだと、同じ残差に対して標準偏差をいくらでも大きくしたくなります。`gaussian_loss` は第2項に相当する一行分の $\log\sigma$ も計算します。

**コード**　`step_15_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Input = std::array<double, 3>;
using Row = Solver::Observation<Input>;

int main() {
    std::mt19937 rng(1);
    std::normal_distribution<double> noise(0, 0.2);
    std::vector<Row> rows;
    for (int repeat = 0; repeat < 4; ++repeat)
        for (double x1 : {-1.0, 0.0, 1.0})
            for (double x2 : {-1.0, 0.0, 1.0})
                for (double x3 : {-1.0, 0.0, 1.0})
                    rows.push_back({{x1, x2, x3}, 2 * x1 - 3 * x2 + 0.5 * x3 + 1 + noise(rng)});

    Solver::Parameters p;
    const std::array<std::size_t, 3> ai{p.real(0, -10, 10), p.real(0, -10, 10), p.real(0, -10, 10)};
    const auto bi = p.real(0, -10, 10);
    const auto si = p.real(1, 0.001, 10); // 追加　全観測に共通する未知sigma

    auto predict = [ai, bi](const Input& x, const McmcState& s) {
        return s.real[ai[0]] * x[0] + s.real[ai[1]] * x[1] + s.real[ai[2]] * x[2] + s.real[bi];
    };

    auto loss = [si](const McmcState& s, const Row& row, double prediction) {
        return Solver::gaussian_loss(row.value, prediction, s.real[si]);
    }; // 観測モデルが重みを掛ける。この例では全行が1。

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict, loss));

    const auto r = session.solve(Solver::Budget::for_steps(80'000));
    if (!r.state) return 1;
    for (auto i : ai) std::cout << r.state->real[i] << ' ';

    std::cout << r.state->real[bi] << ' ' << r.state->real[si] << '\n';
}
```

**出力例**

```text
2.00495 -3.02441 0.542801 0.992596 0.201857
```

最後の値を14と比べてください。同じ仮定の下で同じ推定を二通りに実装したので、探索誤差の範囲で近い値になります。実データで大きく違えば、下限や上限、重み、事前項、試行数の違いを点検します。

全ての残差が0なら $\sigma$ を0に近づけるほど評価値が下がります。測定精度に基づく正の下限を置きます。例の0.001は、あらゆる問題に共通の値ではありません。

### 実習16. 正の尺度を対数で持つ

15の標準偏差を $q=\log\sigma$ とおきます。動かす値は $q$、損失に渡す値は $\exp(q)$ です。同じ幅だけ $q$ を動かすと、元の尺度は同じ倍率で変わります。

**コード**　`step_16_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Input = std::array<double, 3>;
using Row = Solver::Observation<Input>;

int main() {
    std::mt19937 rng(1);
    std::normal_distribution<double> noise(0, 0.2);
    std::vector<Row> rows;
    for (int repeat = 0; repeat < 4; ++repeat)
        for (double x1 : {-1.0, 0.0, 1.0})
            for (double x2 : {-1.0, 0.0, 1.0})
                for (double x3 : {-1.0, 0.0, 1.0})
                    rows.push_back({{x1, x2, x3}, 2 * x1 - 3 * x2 + 0.5 * x3 + 1 + noise(rng)});

    Solver::Parameters p;
    const std::array<std::size_t, 3> ai{p.real(0, -10, 10), p.real(0, -10, 10), p.real(0, -10, 10)};
    const auto bi = p.real(0, -10, 10);
    const auto qi = p.real(0, std::log(0.001), std::log(10.0)); // q=log(sigma)

    auto predict = [ai, bi](const Input& x, const McmcState& s) {
        return s.real[ai[0]] * x[0] + s.real[ai[1]] * x[1] + s.real[ai[2]] * x[2] + s.real[bi];
    };

    auto loss = [qi](const McmcState& s, const Row& row, double prediction) {
        return Solver::gaussian_loss(row.value, prediction, std::exp(s.real[qi]));
    };
    // この例はsolveによる最尤の点推定。標本の事前分布は別途考える。
    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict, loss));

    const auto r = session.solve(Solver::Budget::for_steps(80'000));
    if (!r.state) return 1;
    for (auto i : ai) std::cout << r.state->real[i] << ' ';

    std::cout << r.state->real[bi] << ' ' << std::exp(r.state->real[qi]) << '\n';
}
```

**出力例**

```text
2.00495 -3.02438 0.542771 0.992538 0.201828
```

最後は元の単位に戻した標準偏差です。ここでは同じ尤度の最大点を違う座標で探しているので、評価式に変数変換用の項は加えません。

一方、標本を採るときは、どの量の同じ幅に同じ確率を与えたいかを決めます。 $\sigma$ に対して一様な事前分布を $q$ 上で表すなら、密度に $\exp(q)$ が掛かるので、事前項に $-q$ を加えます。次の16Bでは数値で確かめられます。

### 実習16B. どの範囲を同じくらい起こりやすいと考えるか

**発展実験**　ここでは分布から候補を取り出して平均する `sample` を使います。最もよく合う一組だけ必要なら、まず17へ進み、21を読んでからこの実験へ戻れます。

平均0の測定で、誤差が−1、1、−1、1でした。標準偏差を0.1から4の範囲で推定します。同じデータを使っても、標準偏差そのものに一様な事前分布を置くか、標準偏差の対数に一様な事前分布を置くかで平均が変わります。

たとえば標準偏差1〜2と2〜4はどちらも2倍の幅です。対数上の幅は同じですが、元の尺度の幅は1と2です。どちらに同じ重みを置くかを決めるのは、問題について知っている人です。

**コード**　`step_16b_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    // 平均0の四つの測定誤差。尺度だけが未知。
    const std::array<double, 4> errors{-1, 1, -1, 1};
    S::Parameters p;
    const auto u = p.real(0, std::log(0.1), std::log(4.0));

    for (bool uniform_sigma : {false, true}) {
        // 記録は同じで、事前分布だけを替える。
        auto energy = [=](const McmcState& s) {
            const double log_sigma = s.real[u];
            const double sigma = std::exp(log_sigma);
            double e = uniform_sigma ? -log_sigma : 0.0;
            for (double x : errors) e += S::gaussian_loss(x, 0, sigma);
            return e;
        };
        S::Param opt;
        opt.warmup_steps = 2'000;
        auto fit = S::make_numeric_session(p, energy, opt);
        const auto r = fit.sample(S::Budget::for_steps(102'000),
            [u](const McmcState& s) { return std::exp(s.real[u]); });
        if (!r.summary.mean()) return 1;
        std::cout << *r.summary.mean() << '\n';
    }
}
```

**出力例**

```text
1.22398
1.45398
```

**答え合わせ**　1行目は対数に一様で約1.22、2行目は元の尺度に一様で約1.45です。後者では対数座標の密度に $\exp(u)$ を掛けるため、負の対数に $-u$ が入ります。どちらでも最後に平均するのは `exp(u)` です。誤差の二乗平均の平方根1は、この測定に対して尤度が最大になる尺度です。

### 実習17. 成功か失敗かを観測する

設定 $x$ での試験結果を成功1、失敗0で記録します。一次式の値 $t=ax+b$ は負にもなります。次の式で0から1の確率に変換できます。変換前の $t$ をロジットと呼びます。

$$p=\frac{1}{1+\exp(-t)}$$

**コード**　`step_17_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    std::vector<Row> rows;
    for (int x : {-1, 1})
        for (int j = 0; j < 10; ++j)
            rows.push_back({static_cast<double>(x), j < (x < 0 ? 2 : 8) ? 1.0 : 0.0});
    // x=-1では10回中2回成功、x=1では10回中8回成功。valueは0か1。
    Solver::Parameters p;
    const auto ai = p.real(0, -5, 5), bi = p.real(0, -5, 5);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi]; // 確率ではなくlogitを返す
    };

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict, Solver::BernoulliLogit{}));

    const auto r = session.solve(Solver::Budget::for_steps(60'000));
    if (!r.state) return 1;
    std::cout << r.state->real[ai] << ' ' << r.state->real[bi] << ' '
              << session.model().prediction(1.0, *r.state) << ' '
              << session.model().mean_prediction(1.0, *r.state) << '\n'; // 最後が成功確率
}
```

**出力例**

```text
1.38645 -9.56198e-05 1.38636 0.80001
```

出力の前半は係数、後半は入力1でのロジットと成功確率です。入力1では10回中8回成功したので、最後は約0.8です。`BernoulliLogit` のとき `predict` はロジットを返します。`prediction` はこの生の値を返し、`mean_prediction` が確率へ変換します。

成功確率が最初から表で与えられている場合は、06Bのように `bernoulli_loss` を使う方法があります。予測関数にどちらの単位を使ったかを確認してください。

### 実習18. 測定時間が違う件数を比較する

同じ時間に観測しても、発生件数は毎回少し違います。一定の条件で個々の発生が独立で、単位時間当たりの平均が安定しているときの候補がポアソン分布です。平均が4件なら分散も4、標準偏差は2件です。平均が100件なら標準偏差は10件です。平均が大きくなるほど件数のばらつきは大きくなりますが、平均に対する割合は小さくなります。

負荷 $x$ で1秒当たりの発生率が $\exp(ax+b)$ 件のとき、 $t$ 秒の平均件数は $t\exp(ax+b)$ です。件数には `PoissonLogMean` を使い、平均件数の自然対数を予測関数から返します。

$$\log\lambda=ax+b+\log t$$

**コード**　`step_18_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;

int main() {
    struct Input { double load, seconds; }; // 既知の負荷と観測時間。seconds>0。
    using Row = Solver::Observation<Input>;
    std::vector<Row> rows{{{0, 1}, 1}, {{0, 2}, 5}, {{0, 3}, 6},
                          {{1, 1}, 3}, {{1, 2}, 9}, {{1, 3}, 12}};

    Solver::Parameters p;
    const auto ai = p.real(0, -3, 3), bi = p.real(0, -3, 3);

    auto predict = [ai, bi](const Input& x, const McmcState& s) {
        return s.real[ai] * x.load + s.real[bi] + std::log(x.seconds);
    }; // log(平均件数) = log(単位時間の発生率) + log(時間)

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict, Solver::PoissonLogMean{}));

    const auto r = session.solve(Solver::Budget::for_steps(60'000));
    if (!r.state) return 1;
    std::cout << r.state->real[ai] << ' ' << r.state->real[bi] << ' '
              << session.model().mean_prediction(Input{1, 5}, *r.state) << '\n';
}
```

**出力例**

```text
0.693129 0.693147 19.9996
```

負荷0では計6秒に12件、負荷1では計6秒に24件でした。負荷1で5秒間観測したときの平均件数は $24/6\cdot5=20$ です。最後の出力と照合できます。

観測値は0以上の整数、予測する平均件数は実数です。時間を倍にしたときは期待件数も倍になります。時間を行の重みにすると、この関係を表せません。時間は正の値を使います。

### 実習18B. 四つの標準損失を同じ条件で直接呼ぶ

04、05、17、18の値の単位を一度に確認します。連続値の測定は10、予測0、尺度1、行の重み0.25です。成否は成功、ロジット0。件数は3、平均は2なので、対数平均には約0.693147を渡します。

**コード**　`step_18b_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    // 練習用の数値をこの文字列から順に読む。
    std::istringstream input("10 0 1 0.25 1 0 3 0.6931471805599453");
    using S = McmcEstimator<>; // 標準損失もこの型の公開API。
    // 今回inputは使わないが0を設定しておく。
    using Row = S::Observation<double>;
    // 観測の各値を初期化。
    Row normal{0, 0, 1, 1};
    double predicted, logit, log_mean;
    // 正規誤差の行。
    if (!(input >> normal.value >> predicted >> normal.scale >> normal.weight)) {
        return 1;
    }

    Row binary{0, 0, 1, 1}, count{0, 0, 1, 1}; // 二値・件数も標準観測行で表せる。
    // 生のlogitとlog_meanを読む。
    input >> binary.value >> logit >> count.value >> log_mean;
    // 予測値をreal[0]に持つ候補。独自損失で状態が必要なときにも同じ引数形。
    McmcState state{{predicted}, {}};

    // [単位] 第3引数を順に、予測中心、予測中心、ロジット、平均の対数として渡す。
    S::Gaussian gaussian; // 既知sigmaによる二乗残差とlog sigma。
    S::Huber huber{1.345}; // 標準化残差の切替値。
    // 成功・失敗用。予測引数は確率そのものではない。
    S::BernoulliLogit bernoulli;
    S::PoissonLogMean poisson; // 件数用。予測引数は平均件数の対数。

    // 直接呼び出すと重みなしの損失。観測モデルでの合計値は重み付き。
    std::cout << std::setprecision(10) << gaussian(state, normal, predicted) << ' '
              << huber(state, normal, predicted) << ' ';

    // 二値と件数の採点。
    std::cout << bernoulli(state, binary, logit) << ' ' << poisson(state, count, log_mean)
              << '\n';

    // 実数観測の変換は恒等変換。
    std::cout << S::Gaussian::mean(predicted) << ' ' << S::Huber::mean(predicted) << ' ';

    // 確率と平均件数へ戻す。
    std::cout << S::BernoulliLogit::mean(logit) << ' ' << S::PoissonLogMean::mean(log_mean)
              << '\n';

    // inputを使わない一定値のモデル。
    auto predict = [](double, const McmcState& s) {
        return s.real[0];
    };

    // 明示する事前項。ここでは何も加えない。
    auto prior = [](const McmcState&) {
        return 0.0;
    };
    // 型を直接指定する上級の組み立て方。
    using Model = S::ObservationModel<Row, decltype(predict), S::Gaussian, decltype(prior)>;
    // モデルが扱う観測行の公開型別名。
    static_assert(std::is_same_v<Model::observation_type, Row>);
    // 最初の四引数は必須。Contextなしを既定で使う。
    Model model(std::vector<Row>{normal}, predict, gaussian, prior);

    // 全行と事前項の合計、読み取り専用の観測ビュー。
    std::cout << model(state) << ' ' << model.observations().size() << '\n';
}
```

**出力例**

```text
50 12.5454875 0.6931471806 -0.07944154168
0 0 0.5 2
12.5 1
```

| 行 | 得られる値 | 理由 |
|---|---|---|
| 1 | 50、約12.55、約0.693、約−0.079 | 各損失を単独で呼んだ結果。ここには行の重みが掛からない |
| 2 | 0、0、0.5、2 | 各予測を測定側の単位へ戻した結果 |
| 3 | 12.5、1 | 正規誤差の一行だけをモデルに入れると50に0.25が掛かる |

ポアソン分布で3件を観測したとき、`PoissonLogMean` は $2-3\log 2$ を返します。観測された件数だけで決まる $\log(3!)$ を省くので負になることがあります。`S::poisson_loss(3, 2)` は平均件数そのものを受け取り、階乗の項も含めて約1.712を返します。未知の個数に対する事前項では、個数が違えばこの項も変わります。

### 実習19. 複数の出力と欠測をまとめて扱う

画像上の座標を、共通の倍率と横・縦のずれで変換する問題です。片方の軸しか測れない行があります。一行に入力座標、測れた値、各軸の尺度をまとめます。

**コード**　`step_19_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;

int main() {
    using Point = std::array<double, 2>;
    struct Row {
        Point input;
        std::array<std::optional<double>, 2> value; // 測れない軸はnullopt
        Point sigma{0.1, 0.2}; // 横・縦それぞれの既知の標準偏差
    };
    std::vector<Row> rows{{{0, 0}, {1.0, -1.0}}, {{1, 0}, {3.0, std::nullopt}},
                          {{0, 2}, {std::nullopt, 3.0}}, {{1, 2}, {3.0, 3.0}}};

    Solver::Parameters p;
    const auto ai = p.real(1, 0.1, 5), bxi = p.real(0, -5, 5), byi = p.real(0, -5, 5);

    auto predict = [ai, bxi, byi](const Point& x, const McmcState& s) {
        return Point{s.real[ai] * x[0] + s.real[bxi], s.real[ai] * x[1] + s.real[byi]};
    };

    auto loss = [](const McmcState&, const Row& row, const Point& predicted) {
        double e = 0;
        for (int k = 0; k < 2; ++k)
            if (row.value[k]) e += Solver::gaussian_loss(*row.value[k], predicted[k], row.sigma[k]);
        return e; // 独立な二軸のうち測定できた分だけ足す
    };

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict, loss));

    const auto r = session.solve(Solver::Budget::for_steps(60'000));
    if (!r.state) return 1;
    std::cout << r.state->real[ai] << ' ' << r.state->real[bxi]
              << ' ' << r.state->real[byi] << '\n';
}
```

**出力例**

```text
2.00027 0.999918 -1.00064
```

倍率、横ずれ、縦ずれの順です。欠測を0と書くと、座標0を測ったという情報が入ります。そこで `std::optional` を使い、値がある軸だけを足します。二軸の誤差が相関する場合は、次の19Bで扱うように二つを組にした損失を使います。

### 実習19B. 同時に測った二つの値に相関がある

位置を測るときに、横に大きくずれた測定は縦にも大きくずれやすいとします。「両方とも同じ方向にずれた記録」と「一方は大きく、他方は小さくずれた記録」を区別します。相関係数 $\rho$ が正なら、前者の方が自然です。

両軸の残差をそれぞれの標準偏差で割った値を $u,v$ とします。両方を観測した場合に使う二乗項が次です。

$$\frac{u^2-2\rho uv+v^2}{2(1-\rho^2)}$$

$\rho=0$ を入れると、二つの独立な正規損失の二乗項を足した式になります。 $-1<\rho<1$ の範囲で使います。片方が測れない行は測れた軸の損失だけを使います。

**コード**　`step_19b_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Point = std::array<double, 2>;
struct PointRow {
    Point input, value;                    // 変換前と変換後の座標。
    Point sigma{1, 1};                      // 各軸の既知の標準偏差。
    std::array<bool, 2> present{true, true};  // 測れなかった軸はfalse。
    double rho = 0;                        // 両軸の誤差相関。-1<rho<1。
};

// 出力　[倍率c, 横ずれdx, 縦ずれdy, queryの予測横座標, 予測縦座標]。
std::optional<std::array<double, 5>> fit_coordinates(
    std::vector<PointRow> rows, Point query, Solver::Budget budget) {
    Solver::Parameters p;
    const auto c = p.real(1, 0.2, 3);
    const auto dx = p.real(0, -5, 5), dy = p.real(0, -5, 5);

    auto predict = [c, dx, dy](const Point& x, const McmcState& s) {
        return Point{s.real[c] * x[0] + s.real[dx], s.real[c] * x[1] + s.real[dy]};
    };

    auto loss = [](const McmcState&, const PointRow& row, const Point& y) {
        if (!row.present[0] && !row.present[1]) return 0.0;
        if (!row.present[0]) return Solver::gaussian_loss(row.value[1], y[1], row.sigma[1]);
        if (!row.present[1]) return Solver::gaussian_loss(row.value[0], y[0], row.sigma[0]);
        assert(row.sigma[0] > 0 && row.sigma[1] > 0 && std::abs(row.rho) < 1);
        const double z0 = (row.value[0] - y[0]) / row.sigma[0];
        const double z1 = (row.value[1] - y[1]) / row.sigma[1];
        const double v = 1 - row.rho * row.rho;
        // 同時に観測できた二軸は、相関を含む一つの損失にする。
        return (z0 * z0 - 2 * row.rho * z0 * z1 + z1 * z1) / (2 * v)
             + std::log(row.sigma[0]) + std::log(row.sigma[1]) + 0.5 * std::log(v);
    };

    auto fit = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict, loss));

    const auto r = fit.solve(budget);
    if (!r.state) return std::nullopt;
    const auto& s = *r.state;
    const auto y = fit.model().prediction(query, s); // 独自損失なので生の予測を使う。
    return std::array<double, 5>{s.real[c], s.real[dx], s.real[dy], y[0], y[1]};
}

int main() {
    std::vector<PointRow> rows{
        {{0, 0}, {2, -1}, {0.1, 0.2}, {true, true}, 0.3},
        {{1, 2}, {3.5, 2}, {0.1, 0.2}, {true, true}, 0.3},
        {{2, -1}, {5, 0}, {0.1, 0.2}, {true, false}, 0.3}, // 縦のvalue=0は未使用。
        {{-1, 3}, {0, 3.5}, {0.1, 0.2}, {false, true}, 0.3}};

    const auto r = fit_coordinates(rows, {2, 2}, Solver::Budget::for_steps(40000));
    if (!r) return 1;
    for (double x : *r) std::cout << x << ' ';

    std::cout << '\n';
    return 0;
}
```

**出力例**

```text
1.49999 2.00003 -0.999718 5 2.00025
```

この実験の観測は倍率1.5、横ずれ2、縦ずれ−1の変換に従います。入力点が横2、縦2なら、予測は横5、縦2です。片方しかない行の仮の0は採点しません。**試す**　`rho` を0に変え、両軸を独立に採点する式と一致することを確かめます。ばらつきや相関も未知にする場合は、コード中の対数項も必要です。

### 実習20. シミュレーションで表示を再現する

二台の機械が同時に作業を開始し、ともに終了するまでの時間だけが観測できます。二台の速度が分かれば、それぞれの所要時間の最大値を返せます。

**コード**　`step_20_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Input = std::array<double, 2>; // 二台へ同時に渡す仕事量
using Row = Solver::Observation<Input>;

int main() {
    std::vector<Row> rows{{{2, 0}, 1, 0.1}, {{0, 3}, 1, 0.1},
                          {{4, 3}, 2, 0.1}, {{2, 6}, 2, 0.1}};

    Solver::Parameters p;
    const auto si = p.real(1, 0.1, 10), ti = p.real(1, 0.1, 10); // 二台の速度

    auto predict = [si, ti](const Input& work, const McmcState& s) {
        const double end0 = work[0] / s.real[si];
        const double end1 = work[1] / s.real[ti];
        return std::max(end0, end1); // 両方が終わった時刻を再現する
    };

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict));

    const auto r = session.solve(Solver::Budget::for_steps(60'000));
    if (!r.state) return 1;
    std::cout << r.state->real[si] << ' ' << r.state->real[ti] << ' '
              << session.model().prediction(Input{6, 3}, *r.state) << '\n';
}
```

**出力例**

```text
1.99994 2.99998 3.00009
```

最初の二つは速度です。仕事量6と3なら、一台目が約3時間、二台目が約1時間かかり、最後の出力は約3になります。一台だけを使う観測も含めると、両方の速度を区別しやすくなります。

**予測の条件**　同じ状態と入力には同じ値を返します。毎回新しい乱数で故障を起こすような予測では、候補を変えていなくても採点が変わります。乱数を含む現象では、観測結果の確率を計算する方法や、固定したシナリオで期待値を近似する方法を検討します。

### 設計練習　観測できるものだけを採点する

レジで「1時間の来客数が20人」「4人中3人が購入」「総売上が2,100円」と記録されました。全て同じ採点式に入れてよいでしょうか。

来客数は観測時間を考慮した件数、購入は試行数が分かる成否、売上は価格と購入数をつないだ金額です。単位をそろえる前に、どういう手順で得られた量かを考えます。もし総売上が、既に登録した購入履歴と固定価格だけから完全に計算できるなら、独立な観測としてもう一度足すと同じ情報を二度使います。複数の出力に相関がある場合は19Bのように一緒に採点します。

## 第4部　一組に決めず、予測の幅を調べる

**この部でできるようになること**　同程度に説明力のある候補が複数あるときに、予測や行動の判断を一つにまとめます。

### 一組を選ぶだけでは足りない理由

06Bの出荷比率と試験結果から、装置がAである確率は $4/7$、Bは $3/7$ でした。次の試験の成功率がAなら0.25、Bなら0.75と分かっています。装置の種類だけを一つ答えるならAが有力です。ところが次の成功確率を予測するときは、Bの可能性も残っています。

$$p=\frac{4}{7}\cdot0.25+\frac{3}{7}\cdot0.75=\frac{13}{28}$$

約0.464です。Aに決めてしまった場合の0.25と大きく違います。全ての候補とその確率を並べられればこの計算で済みます。未知の実数や組合せが多く、全候補を並べることが難しい問題で役立つのが標本です。

| 必要な答え | 状態から取り出すもの | まとめ方 |
|---|---|---|
| 候補を一組 | 最良の状態 | `solve` でそのまま取得 |
| 平均二乗誤差が小さい予測 | 各候補での予測 | `sample` の平均 |
| ある種類である確率 | その種類なら1.0、ほかは0.0 | `sample` の平均 |
| 絶対誤差が小さい予測 | 各候補での予測対象の値 | `sample_each` で保存して中央値を取る |
| 期待費用が小さい行動 | 各行動の費用 | 行動別に平均して最小を選ぶ |

### 実習21. 候補ごとに予測し、その平均と分散を求める

02の装置で、今度は係数そのものより、入力4での表示に関心があるとします。測定の標準偏差は0.5です。出力が直線上に並んでいても、測定が少なければ近い傾きや切片も十分あり得ます。

一つの仮説を今の状態とし、少し変えた候補へ移るか、今の状態に留まるかを繰り返します。この状態の列を**鎖**、列から取り出した状態を**標本**と呼びます。評価値が小さいほど現れやすくなるように動かす仕組みが、マルコフ連鎖モンテカルロ法（MCMC）です。

負の対数尤度と負の対数事前密度を足した値を $E$ とすると、各状態の確率または密度は $\exp(-E)$ に比例します。観測を見た後のこの分布を**事後分布**と呼びます。得点用に独自の罰を置いた場合、対応する分布に現実の確率としての意味があるかは別途確認します。

**コード**　`step_21_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    std::vector<Row> rows{{0, 1, 0.5}, {1, 3, 0.5}, {2, 5, 0.5}, {3, 7, 0.5}};

    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    Solver::Param param;
    param.warmup_steps = 4'000; // 標本を記録しない準備の遷移数
    param.sample_stride = 2; // 各鎖で2遷移ごとに標本を記録

    auto session = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict), param);
    // solveを先に呼ぶ必要はない。x=4での平均表示を候補ごとに計算する。
    const auto sampled = session.sample(Solver::Budget::for_steps(84'000),
        [&](const McmcState& s) { return session.model().mean_prediction(4.0, s); });
    const auto& mean = sampled.summary.mean();
    const auto variance = sampled.summary.variance();
    if (!mean || !variance) return 1;
    std::cout << *mean << ' ' << *variance << ' ' << sampled.summary.count()
              << ' ' << sampled.warmup_remaining << '\n';
}
```

**出力例**

```text
9.02032 0.384148 40000 0
```

| 出力 | 読み方 |
|---|---|
| 1番目 | 各標本で入力4の表示を予測し、その値を平均。約9 |
| 2番目 | 標本間での予測値の分散。約0.38 |
| 3番目 | 集計した数。今回は40,000件 |
| 4番目 | 残りの準備遷移数。今回は0 |

**40,000になる理由**　最初の4,000遷移で移動幅を調整し、初期値の影響を弱めます。これを `Warmup` と呼びます。この期間は数えません。残り80,000遷移で、同じ鎖が2回動こうとするたびに一度記録します。候補が退けられて同じ状態に留まっても、記録するタイミングならその状態を含めます。

**分散に何が含まれるか**　集計したのは係数を変えたときの平均表示です。次の一回の実測を予測するなら、平均0で独立な標準偏差0.5の測定誤差がさらに加わります。この例での実測値の予測分散はおよそ $0.38+0.5^2=0.63$ です。標準偏差が候補ごとに異なるときは、各候補での測定分散も平均して足します。

**試す**　予算を3,000に減らすと準備だけで終わります。`mean()` は空で、`warmup_remaining` は1,000です。このプログラムは空の平均を参照しないよう途中で終了します。続行したいときは同じSessionで `sample` を再度呼びます。準備のために `solve` を挟む必要はありません。

### 実習21B. 平均してから変換するか、変換してから平均するか

17の成功確率の例で、装置AとBが半々、試験の成功率がそれぞれ0.5と0.9とします。まだどちらの装置かを見分ける観測はありません。次の試験の成功確率は $(0.5+0.9)/2=0.7$ です。

**コード**　`step_21b_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    using Solver = McmcEstimator<>;
    using Row = Solver::Observation<int>;
    Solver::Parameters p;
    const auto type = p.category(0, 2);

    // 同じ試験で、装置 A は成功率 0.5、装置 B は 0.9。
    auto predict = [type](int, const McmcState& s) {
        return s.discrete[type] == 0 ? 0.0 : std::log(9.0);
    };

    // まだ試験を行っていない。どちらの装置も同じ確率とする。
    auto model = Solver::make_observation_model(
        std::vector<Row>{}, predict, Solver::BernoulliLogit{});
    auto fit = Solver::make_numeric_session(p, std::move(model));

    const auto out = fit.sample(Solver::Budget::for_steps(50'000),
        [&](const McmcState& s) {
            const double logit = fit.model().prediction(0, s);
            const double prob = fit.model().mean_prediction(0, s);
            return std::array<double, 2>{logit, prob};
        });
    if (!out.summary.mean()) return 1;

    const auto& avg = *out.summary.mean();
    std::cout << Solver::BernoulliLogit::mean(avg[0]) << ' ' << avg[1] << '\n';
}
```

**出力例**

```text
0.750233 0.700226
```

最初はロジットを平均してから確率に戻した約0.75、次は確率に戻してから平均した約0.70です。ロジットは0と $\log 9$ なので、平均ロジットは $\log 3$ です。これを確率へ戻すと $3/(1+3)=0.75$ になります。

次の一回の成功率を予測するには**二つ目**を使います。`mean_prediction` は渡した一状態での平均を返します。さらに状態について平均する仕事は `sample` の集計が担当しています。

### 準備の量はどう決めるか

最初は提案幅や開始点の影響が強く残ります。準備の後、候補を十分に行き来できることを確認してから集計値を使います。全ての観測が届く前に準備を済ませても、観測を追加すると分布が変わるため必要な準備量も再設定されます。`solve` のために標本採取を先に行う必要もありません。

1. まず標本が何件採れたかを見ます。0件なら残りの準備量が多いのか、間引きの前で止まったのかを調べます。
2. 同じ条件で予算を増やし、自分が答える量がどの程度変わるか調べます。初期値の違う鎖でも比べます。
3. 提案が大きすぎてほぼ全て棄却される場合、値域や尺度を点検します。ほとんど受理されても極端に小さな変更だけなら広い領域を調べられません。
4. 同じ場所に留まる遷移も含めます。相関の強い標本では、記録数と独立な測定の数は一致しません。間隔を増やすだけでは偏りを取り除けません。

### 実習22. 分割した標本を合算し、観測が変わったら集計を切り替える

21で入力4と5の二つを予測します。`sample` は呼び出しごとに新しい集計を返します。鎖の状態は次の呼び出しへ続きます。複数回を合算するなら、`Moments` をループの外に置いて `sample_each` から値を足します。

**コード**　`step_22_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    Solver::Param param;
    param.warmup_steps = 4'000;
    param.sample_stride = 2;
    std::vector<Row> rows{{0, 1, 0.5}, {1, 3, 0.5}, {2, 5, 0.5}, {3, 7, 0.5}};

    auto model = Solver::make_observation_model(std::move(rows), predict);

    auto session = Solver::make_numeric_session(p, std::move(model), param);
    using Session = decltype(session);
    Session::Moments<std::array<double, 2>> totals; // x=4,x=5での予測を同時に集計
    auto revision = session.revision();
    for (int part = 0; part < 3; ++part) {
        if (part == 2) session.add_observations(std::vector<Row>{{4, 9, 0.5}});
        if (session.revision() != revision) {
            totals = {}; // 古い観測条件の標本を混ぜない
            revision = session.revision();
        }
        session.sample_each(Solver::Budget::for_steps(42'000),
            [&](const McmcState& s, double energy, int chain) {
                (void)energy;
                (void)chain; // 必要なら診断・保存に利用できる
                totals.add({session.model().mean_prediction(4.0, s),
                            session.model().mean_prediction(5.0, s)});
            });
    }
    if (!totals.mean()) return 1;
    std::cout << (*totals.mean())[0] << ' ' << (*totals.mean())[1]
              << ' ' << totals.count() << '\n';
}
```

**出力例**

```text
9.00276 11.0066 19000
```

三回の呼び出しがそれぞれ42,000遷移、準備が4,000、間隔が2です。最後の出力が19,000になる過程をたどります。

| 回 | 今回の追加 | 今回使う準備 | 新たに集計する標本 | 集計器に残る標本 |
|---|---|---:|---:|---:|
| 1 | なし | 4,000 | 19,000 | 19,000 |
| 2 | なし | 0 | 21,000 | 40,000 |
| 3 | 入力4の測定を追加 | 4,000 | 19,000 | 19,000 |

三回目に `revision()` が変わったので、先の40,000件を新しい集計に混ぜません。予測先を4と5から6と7に入れ替える場合も、集計の意味が変わります。予測先だけの変更は `revision()` に現れないため、自分で集計を分けます。

### 実習23. 複数の初期値から探索し、予測する

21では一つの鎖を使いました。評価値の小さい領域が離れている場合、初期値によって見つかる候補が変わることがあります。複数の鎖を異なる領域から動かしてみます。

1. `make_numeric_session` の第5引数で鎖数を3にします。この時点では同じ初期値が3個です。
2. `p.initial()` を3個コピーし、それぞれの傾きと切片を変えます。
3. `restart` に3個を渡します。変数の数、範囲、種類はそろえます。
4. `solve_view` の直後に最良候補を読み、続く `sample` で入力4の表示を集計します。

**コード**　`step_23_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10, 0.2), bi = p.real(0, -10, 10, 0.2); // 最初の変更幅

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    Solver::Param param;
    param.warmup_steps = 6'000;
    param.sample_stride = 3;

    Solver::MoveParam moves;
    moves.difference_probability = 0.1; // 3鎖以上のWarmup/Sampleで使う
    std::vector<Row> rows{{0, 1, 0.5}, {1, 3, 0.5}, {2, 5, 0.5}, {3, 7, 0.5}};

    auto model = Solver::make_observation_model(std::move(rows), predict);

    auto session = Solver::make_numeric_session(p, std::move(model), param, moves, 3);
    std::vector<McmcState> starts(3, p.initial());
    starts[0].real[ai] = -2;
    starts[0].real[bi] = 2;
    starts[1].real[ai] = 2;
    starts[1].real[bi] = 1;
    starts[2].real[ai] = 4;
    starts[2].real[bi] = 0;
    session.restart(std::move(starts)); // 同じ変数構造で、開始値だけを変更

    const auto report = session.solve_view(Solver::Budget::for_steps(30'000));

    const auto best = session.best(); // 状態のコピーを省いた読み取り
    if (!report.has_estimate || !best.state) return 1;
    std::cout << best.state->real[ai] << ' ' << best.state->real[bi] << ' ';
    // best.stateはこの実行以降に使わない。
    const auto sampled = session.sample(Solver::Budget::for_steps(60'000),
        [&](const McmcState& s) { return session.model().mean_prediction(4.0, s); });
    if (!sampled.summary.mean()) return 1;
    std::cout << *sampled.summary.mean() << ' ' << sampled.summary.count() << '\n';
}
```

**出力例**

```text
2 1 9.0264 18000
```

最初の二つは最良候補の傾きと切片、続いて予測平均と標本数です。60,000遷移から準備6,000を引いた54,000遷移を3鎖で分けます。各鎖18,000遷移で3遷移に一度なので、合計18,000標本です。

`difference_probability=0.1` は、準備と採取中に他の二つの鎖の差を移動に使う確率です。差を取る二つと、動かす一つで3鎖が必要です。既定の伸縮提案も別に使われます。

**結果を信用する前に**　この例の一次式は動作確認用です。実際に複数の峰がある場合、最良の一組が見つかっても各峰にいるべき割合まで分かるとは限りません。総予算が同じなら一鎖当たりの遷移が減ります。開始点や乱数種を変え、最終的に使う予測や行動が安定するか確認します。

### 実習23B. 推定の先で、どの操作を選ぶか決める

機械の設定を−1、0、1、2のいずれかにできます。設定 $x$ での平均費用は $a(x-b)^2$ と考えます。測定した費用は−1で4、0で1、2で1です。費用が小さい設定を一つ選びます。

係数が $a=1,b=1$ なら最良は設定1です。しかし測定には誤差があり、別の係数も十分に考えられます。標本を一組取るたびに、**同じ標本で全設定を採点**します。平均だけで選ぶなら `risk=0`、ばらつきにも費用を設定するなら正の値を渡します。

$$\mathrm{score}(j)=\mathrm{mean}(j)+\mathrm{risk}\cdot\mathrm{sd}(j)$$

この例の標準偏差は、未知の係数が違うと平均費用がどれくらい変わるかを表します。費用の揺れを嫌う度合いは、実際に評価される目的に合わせて決めます。

**コード**　`step_23b_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;
struct Decision {
    std::size_t index;       // actionsの添字。
    double setting;          // 実際に採用する設定値。
    double mean_cost;        // この設定値での、未知パラメータに関する平均予測コスト。
    double model_cost_sd;    // 未知パラメータに由来する予測コストの標準偏差。
    std::uint64_t samples;
};

// 入力　input=試した設定、value=測ったコスト、scale=既知の測定誤差。
// actionsは選べる設定値、risk>=0は不確かさをどれだけ嫌うか。0なら平均だけで選ぶ。
// 出力　平均コスト+risk*標準偏差が最小の設定。標本2件未満ならnullopt。
std::optional<Decision> choose_setting(std::vector<Row> rows, std::vector<double> actions,
                                      double risk, std::uint64_t total_steps) {
    assert(!actions.empty() && std::isfinite(risk) && risk >= 0);

    Solver::Parameters p;
    const auto a = p.real(1, 0.1, 4), b = p.real(0, -5, 5);

    auto predict = [a, b](double x, const McmcState& s) {
        const double d = x - s.real[b];
        return s.real[a] * d * d;
    };

    Solver::Param settings;
    settings.warmup_steps = 4000;

    auto fit = Solver::make_numeric_session(p,
        Solver::make_observation_model(std::move(rows), predict), settings, {}, 4);
    using Fit = decltype(fit);
    Fit::Moments<std::vector<double>> moments; // この関数内では同じ目的関数・行動列を使う。
    const auto revision = fit.revision();
    std::vector<double> costs;
    costs.reserve(actions.size());
    while (total_steps > 0) {
        const auto chunk = std::min<std::uint64_t>(total_steps, 5000);
        fit.sample_each(Solver::Budget::for_steps(chunk), [&](const McmcState& s, double, int) {
            costs.clear();
            for (double action : actions) costs.push_back(fit.model().prediction(action, s));
            moments.add(costs); // 棄却された遷移の現状態も集計される。
        });
        if (fit.revision() != revision) return std::nullopt; // 異なる目的関数の集計を混ぜない。
        total_steps -= chunk;
    }
    const auto variance = moments.variance();
    if (!variance) return std::nullopt;
    const auto& mean = *moments.mean();
    std::size_t best = 0;
    auto score = [&](std::size_t j) {
        return mean[j] + risk * std::sqrt(std::max(0.0, (*variance)[j]));
    };
    for (std::size_t j = 1; j < actions.size(); ++j) {
        if (score(j) < score(best)) best = j;
    }
    return Decision{best, actions[best], mean[best],
                    std::sqrt(std::max(0.0, (*variance)[best])), moments.count()};
}

int main() {
    std::vector<Row> rows{{-1, 4, 0.5}, {0, 1, 0.5}, {2, 1, 0.5}};

    const auto r = choose_setting(rows, {-1, 0, 1, 2}, 0.5, 60000);
    if (!r) return 1;
    std::cout << r->index << ' ' << r->setting << ' ' << r->mean_cost << ' '
              << r->model_cost_sd << ' ' << r->samples << '\n';
    return 0;
}
```

**出力例**

```text
2 1 0.0788475 0.201249 56000
```

**読み方**　先頭の2は設定一覧の0始まりの添字で、実際の設定はその次の1です。続いて費用の平均、標準偏差、標本数が並びます。5,000遷移ずつ分けても、合計60,000遷移のうち最初の4,000だけが準備に使われます。

**考えてみる**　ある行動の費用が90%で0、10%で100、もう一つはどの場合も4とします。平均費用は10と4です。標本ごとに最小費用の行動を選んで多数決すると前者を選びやすくなります。平均費用を小さくしたいときは、行動ごとに費用を平均して比較します。

### 自分で判断する練習

- 一番有力な係数を一組提出するなら、まず `solve` の結果を比較します。
- 予測確率が必要なら、成功確率へ戻してから平均します。21Bの前後の単位を思い出してください。
- 観測が追加されたら、古い標本を使い回してよいかを考えます。通常、観測の前後で分布が変わります。22のように更新された条件で集計し直します。
- 複数の鎖がそれぞれ別の峰にとどまるときは、単に鎖ごとの件数をそろえても各峰の確率は決まりません。初期値を変えた実行間でも判断が一致するか確認します。

## 第5部　モデルや候補の作り方を自分で決める

**この部でできるようになること**　標準の観測モデルや数値状態に置けない制約が出てきたとき、必要な部分を選んで自作します。

| 困ったこと | まず変える部分 | そのまま使える部分 |
|---|---|---|
| 同じ行の複数の測定をまとめて評価したい | 行型、予測、損失 | 項の合算、重み付け、数値提案 |
| 他の行を読まないと点数が決まらない | 状態全体から総点を返す関数 | 数値提案と実行管理 |
| 一つの変数で変わる項が少ない | 全評価に加えて `candidate` | 同期・初期評価での全計算 |
| 合計一定、順列などの制約を保ちたい | 状態の型と提案 | 独立行の観測モデル、予算・結果処理 |
| 進む確率と戻る確率が違う | 提案比の計算 | モデルの評価値と標本集計 |

**対称性を手で確認する例**　0、1、2を動くとき、左か右かを半々で決め、端を越えたらその場に留まれば、0から1と1から0への移動提案はどちらも半分です。0から左へ進もうとしたときに方角を選び直すと、0から1は必ず、1から0は半分になります。前者には `symmetric_move` を使えます。後者を標本採取に使うには28の補正が必要です。

### 実習24. 直前の誤差を引き継ぐ測定を採点する

測定器のずれが次の時刻にも少し残ります。時刻 $i$ の残差を $r_ {i}$ とすると、直前の残差のうち割合 $\rho$ が残ります。新たな誤差は $r_ {i}-\rho r_ {i-1}$ です。

これを計算するため、観測列全体を持つ関数を渡します。関数は状態を一つ受け取り、その候補の総評価値を一つ返します。

**コード**　`step_24_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    std::vector<Row> rows{{0, 1}, {1, 3}, {2, 5}, {3, 7}}; // 時間順に並べる

    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);
    const double rho = 0.6, sigma = 0.2; // 誤差の持続率、新しい誤差の標準偏差

    auto energy = [rows = std::move(rows), ai, bi, rho, sigma](const McmcState& s) {
        double e = 0, previous = 0;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            const double residual = rows[i].value - (s.real[ai] * rows[i].input + s.real[bi]);
            const double z = i == 0 ? residual * std::sqrt(1 - rho * rho) / sigma
                                  : (residual - rho * previous) / sigma;
            e += 0.5 * z * z;
            previous = residual;
        }
        return e; // 全体の負の対数尤度。既知のrho,sigmaにだけ依存する定数は省略。
    };

    // 観測モデルを組み立てず、全体評価をそのまま渡す。
    auto session = Solver::make_numeric_session(p, std::move(energy));

    const auto r = session.solve(Solver::Budget::for_steps(40'000));
    if (!r.state) return 1;
    std::cout << r.state->real[ai] << ' ' << r.state->real[bi] << '\n';
}
```

**出力例**

```text
2.00001 1.00003
```

傾きと切片が約2と1になります。最初の残差には前の観測がないため、同じ仕組みが十分前から続いていたと仮定し、標準偏差 $\sigma/\sqrt{1-\rho^2}$ を使います。ここでは $\rho$ も $\sigma$ も既知なので両者にしか依存しない加算項を省きました。推定変数にするときは正規化に必要な項を戻します。

### 実習25. 変わった端子に関連する測定だけ計算し直す

四つの端子間の電圧差を測ります。端子0は0Vです。例えば端子1だけを動かしたとき、端子3と2の差は変わりません。変更の影響を受ける観測の番号をあらかじめ端子別に保存します。

**コード**　`step_25_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;

int main() {
    struct Row { std::size_t a, b; double difference; };
    struct Model {
        std::vector<Row> rows;
        std::vector<std::vector<std::size_t>> incident;
        double term(std::size_t k, const McmcState& s) const {
            const auto& row = rows[k];
            return Solver::gaussian_loss(row.difference, s.real[row.a] - s.real[row.b], 0.1);
        }
        double operator()(const McmcState& s) const {
            double e = 0;
            for (std::size_t k = 0; k < rows.size(); ++k) e += term(k, s);
            return e;
        }
        double candidate(const McmcState& old, const McmcState& next, double old_energy) const {
            std::optional<std::size_t> changed;
            for (std::size_t j = 0; j < next.real.size(); ++j) if (old.real[j] != next.real[j]) {
                if (changed) return (*this)(next); // 複数変更なら全評価へ戻す
                changed = j;
            }
            double e = old_energy;
            if (changed) for (auto k : incident[*changed]) e += term(k, next) - term(k, old);
            return e; // 増分ではなく、新候補の目的関数全体を返す
        }
    };
    // 端子aの電圧−端子bの電圧。全端子が測定を介して端子0につながる。
    Model model{{{1, 0, 1}, {2, 1, 1}, {3, 2, 1}, {3, 0, 3}}, std::vector<std::vector<std::size_t>>(4)};
    for (std::size_t k = 0; k < model.rows.size(); ++k) {
        model.incident[model.rows[k].a].push_back(k);
        model.incident[model.rows[k].b].push_back(k);
    }

    Solver::Parameters p;
    p.real(0, 0, 0); // 基準端子0は0Vに固定。添字は存在するが探索では動かない。
    for (int i = 1; i < 4; ++i) p.real(0, -5, 5);

    auto session = Solver::make_numeric_session(p, std::move(model));

    const auto r = session.solve(Solver::Budget::for_steps(60'000));
    if (!r.state) return 1;
    for (double v : r.state->real) std::cout << v << ' ';

    std::cout << '\n';
}
```

**出力例**

```text
0 1.00016 2.00003 3.00022
```

出力は端子0から順に約0、1、2、3です。全端子へ同じ電圧を足しても電圧差は変わらないので、基準端子を固定してあります。

`operator()` は全ての項を足します。`candidate` は変更前の合計から該当項を引き、新しい該当項を足した**候補の総評価値**を返します。複数の端子が変わったら全計算へ戻します。これで同じ測定を二重に処理する心配がありません。

**手元への移植**　最初は `operator()` だけで動かします。次に、小さなランダムな状態の組で `candidate` と全計算を比較してから速度を測ります。提案は棄却され得るので、評価しただけの候補を現在状態として保存しないでください。

### 実習26. 合計1を保つ混合割合を動かす

三種類の材料の割合を推定します。全てが0以上で合計1です。三つを別々に動かすと、ほとんどの候補が合計の条件を外れてしまいます。

**コード**　`step_26_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    struct Mixture { std::array<double, 3> weight; };
    using Solver = McmcEstimator<Mixture>; // 今回の状態型を指定
    const std::array<std::array<double, 3>, 3> response{{{1, 0.2, 0}, {0, 1, 0.5}, {0.1, 0, 1}}};
    const std::array<double, 3> observed{0.26, 0.55, 0.52};

    auto energy = [response, observed](const Mixture& s) {
        double e = 0;
        for (int k = 0; k < 3; ++k) {
            double predicted = 0;
            for (int j = 0; j < 3; ++j) predicted += response[k][j] * s.weight[j];
            e += Solver::gaussian_loss(observed[k], predicted, 0.02);
        }
        return e;
    };

    auto move = Solver::symmetric_move([](const Mixture&, Mixture& next,
                                      Solver::Rng& rng, const Solver::MoveContext&) {
        const int i = rng.integer(3), j = (i + 1 + rng.integer(2)) % 3; // 異なる二成分
        const double amount = 0.1 * (2 * rng.uniform() - 1); // -0.1以上0.1未満
        next.weight[i] += amount;
        next.weight[j] -= amount; // 合計1を保つ
        return next.weight[i] >= 0 && next.weight[j] >= 0; // 範囲外は切り詰めず棄却
    });
    const Mixture initial{{1.0 / 3, 1.0 / 3, 1.0 / 3}};

    auto session = Solver::make_session(std::vector<Mixture>{initial}, energy, move);

    const auto r = session.solve(Solver::Budget::for_steps(60'000));
    if (!r.state) return 1;
    for (double w : r.state->weight) std::cout << w << ' ';

    std::cout << std::accumulate(r.state->weight.begin(), r.state->weight.end(), 0.0) << '\n';
}
```

**出力例**

```text
0.200008 0.299973 0.500019 1
```

出力は三つの割合と合計です。二成分を選び、一方に足す分だけ他方から引くので合計は保たれます。負になった場合、その試行は棄却します。成功するまで選び直すと、端に近い状態ほど選ばれ方が変わることがあります。

`symmetric_move` は、行きと帰りの提案が同じ確率になることを利用者が確認した上で使います。`true` は候補を評価してよいという合図で、その候補の採用まで決めるものではありません。

### 実習27. 順列を状態にし、二要素を交換する

「2が0より先」「2が1より先」「0が1より先」という比較が得られました。比較が正しい確率を0.9とします。各位置にどの要素があるかを配列で表し、二か所の交換を提案します。

**コード**　`step_27_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    struct Order { std::array<int, 3> item; };
    using Solver = McmcEstimator<Order>;
    const std::array<std::array<int, 2>, 3> comparisons{{{2, 0}, {2, 1}, {0, 1}}}; // 左が先という観測

    auto energy = [comparisons](const Order& s) {
        std::array<int, 3> position{};
        for (int i = 0; i < 3; ++i) position[s.item[i]] = i;
        double e = 0;
        for (auto pair : comparisons)
            e -= std::log(position[pair[0]] < position[pair[1]] ? 0.9 : 0.1);
        return e; // 比較が誤る確率を0.1と仮定
    };

    auto move = Solver::symmetric_move([](const Order&, Order& next,
                                      Solver::Rng& rng, const Solver::MoveContext&) {
        const int i = rng.integer(3), j = (i + 1 + rng.integer(2)) % 3;
        std::swap(next.item[i], next.item[j]); // 順列を壊さずに候補を作る
        return true;
    });

    auto session = Solver::make_session(std::vector<Order>{Order{{0, 1, 2}}}, energy, move);

    const auto r = session.solve(Solver::Budget::for_steps(20'000));
    if (!r.state) return 1;
    for (int x : r.state->item) std::cout << x << ' ';

    std::cout << '\n';
}
```

**出力例**

```text
2 0 1
```

出力は先頭から2、0、1です。`item[i]` が位置から要素へ、`position[id]` が要素から位置への対応です。比較が食い違っても、矛盾する比較を確率0.1として採点できるので、実行可能な候補が全て消えることはありません。

### 実習28. 提案の偏りを補正する

装置の事前確率は三種類で同じ、成功率は0.2、0.5、0.8です。成功を一度見ました。そこで種類ごとの確率は、それぞれを合計1.5で割った約0.133、0.333、0.533です。

一方、新しい候補を作る都合で、種類0、1、2を0.6、0.3、0.1の確率で試すとします。この選び方を補正して標本を採ります。

**コード**　`step_28_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    struct Kind { int id; };
    using Solver = McmcEstimator<Kind>;
    const std::array<double, 3> success{0.2, 0.5, 0.8}; // 各種類の既知の成功率
    const std::array<double, 3> q{0.6, 0.3, 0.1}; // 自分で候補を選ぶ確率。成功率とは別。

    auto energy = [success](const Kind& s) { return -std::log(success[s.id]); };
    // 3種類の事前確率は等しく、成功を1回観測した場合を推定する。
    auto move = Solver::hastings_move([q](const Kind& old, Kind& next,
                                      Solver::Rng& rng, const Solver::MoveContext&) {
        const double u = rng.uniform();
        next.id = u < q[0] ? 0 : u < q[0] + q[1] ? 1 : 2;
        return std::log(q[old.id]) - std::log(q[next.id]); // 逆向き/順向きの対数
    });

    auto session = Solver::make_session(std::vector<Kind>{{0}}, energy, move);

    const auto r = session.sample(Solver::Budget::for_steps(100'000), [](const Kind& s) {
        std::array<double, 3> indicator{};
        indicator[s.id] = 1;
        return indicator; // 平均すると各種類の出現割合になる
    });
    if (!r.summary.mean()) return 1;
    for (double probability : *r.summary.mean()) std::cout << probability << ' ';

    std::cout << '\n';
}
```

**出力例**

```text
0.131373 0.327165 0.541462
```

出力は3種類が標本に現れた割合です。候補を選ぶ確率を $q$ とすると、今の種類 $i$ から $j$ へ移る提案で返すのは $\log q_ {i}-\log q_ {j}$ です。例えば0から2なら $\log(0.6/0.1)=\log 6$ です。2から0へ戻る提案の方が6倍出やすいことを反映します。

一般に使うのは**逆向きの提案確率を順向きで割った値の自然対数**です。成功の確率は評価関数に、提案の確率は `hastings_move` に使います。この二つを入れ替えないようにします。

### 自作した評価と提案を検査する

小さい状態なら全ての候補を列挙し、各候補の重みを算出できます。数値を扱いやすくするために最小の評価値を全候補から引き、次の式で確率を計算します。

$$p_ {i}=\frac{\exp(-(E_ {i}-E_ {\min}))}{\sum_ {j}\exp(-(E_ {j}-E_ {\min}))}$$

少なくとも一候補が有限であることを確かめてから使います。28のように標本から測った各状態の割合と比べます。差が大きい場合は、提案比の向き、禁止候補の引き直し、到達できない状態、棄却された回の集計漏れを調べます。候補ごとの総点が正しいかは、提案の検査とは別に04Bの方法で確かめられます。

## 第6部　実行を自分で制御する

**この部でできるようになること**　どのオブジェクトが何を持っているかを理解し、必要な場合に実行段階を手で分けます。通常の使い方は23までで扱ったセッションで足ります。

| 役割 | `Session` を使う場合 | 推定器を直接使う場合 |
|---|---|---|
| モデルと提案の持ち主 | セッション | 呼び出し側 |
| 予算 | 呼ぶたびに値を渡す | 変更可能な変数を参照で渡し、消費した遷移数が反映される |
| 準備 | 採取前に必要な分を自動で進める | `Phase::Warmup` を自分で実行する |
| 観測変更 | 変更を登録し、次の実行で再評価 | 変更メソッドにも予算を渡し、再評価を始める |
| 標本の行き先 | `sample` または `sample_each` | `run` の最後の引数で受け取る |

### 実習29. 初期状態、モデル、提案を別々に用意する

02の動作を少し分解します。`Parameters` から状態と範囲を取り出し、標準の提案方法を作ります。ここでは引き続きSessionが実行の進捗を管理します。

**コード**　`step_29_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    auto model = Solver::make_observation_model(std::vector<Row>{{0, 1}, {1, 3}, {2, 5}, {3, 7}}, predict);
    std::vector<McmcState> initial{p.initial()}; // 開始状態のコピー

    auto move = Solver::make_numeric_move(p.domain()); // 範囲から数値用の変更方法を作る
    // make_numeric_sessionがまとめて行っていた組み立てを、明示して書く。
    auto session = Solver::make_session(std::move(initial), std::move(model), std::move(move));

    const auto r = session.solve(Solver::Budget::for_steps(30'000));
    if (!r.state) return 1;
    std::cout << r.state->real[ai] << ' ' << r.state->real[bi] << '\n';
}
```

**出力例**

```text
2.00044 0.998879
```

出力を02と比べてください。`p.initial()` は開始する係数、`p.domain()` は範囲や移動幅の情報です。初期状態のベクトルに違う値を入れれば、最初から複数鎖を別の値で始められます。独自状態なら26のように提案も自分で作ります。

### 実習29B. 乱数と提案を切り離して調べる

状態に実数一つと種類ID一つを持たせます。乱数の種は17、手で確かめる提案は12回です。この節では正規分布から選んだ変更量が想定した範囲に収まっているか、候補を作る部分だけを検査します。

**コード**　`step_29b_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    // 練習用の数値をこの文字列から順に読む。
    std::istringstream input("17 12");
    using S = McmcEstimator<>; // 数値提案と補助乱数の公開型を利用。

    std::uint64_t seed;
    int trials;
    if (!(input >> seed >> trials)) {
        return 1;
    }

    assert(trials >= 1);

    S::Rng rng(seed); // seedを明示して再現可能にする。省略時は1。
    const auto raw = rng.next(); // 64bit符号なし整数。
    const double u = rng.uniform(); // 0以上1未満。
    // 0より大きく1以下の乱数の対数。有限で0以下。
    const double log_u = rng.log_uniform();
    const double z = rng.normal(); // 平均0、標準偏差1の正規乱数。
    // 0以上7未満の整数。引数は正で2^31-1以下。
    const int index = rng.integer(7);

    std::cout << std::setprecision(12) << raw << ' ' << u << ' ' << log_u << ' ' << z << ' '
              << index << '\n';

    S::Domain domain; // Parametersを介さず、状態の範囲と形を直接定義。
    // lower,upper,scale。直接指定ではscale>0が必要。
    domain.real.push_back({-5, 5, 0.4});
    // lower,upper,categorical。ID 0,1,2。
    domain.discrete.push_back({0, 2, true});

    // 診断では適応と重い裾を無効にして幅を見やすくする。
    S::MoveParam options;
    options.adapt = false; // 受理履歴による幅変更をしない。
    options.cauchy = false; // Searchでも正規の変更幅を使う。
    options.stretch_probability = 0; // 集団操作を使わない診断。

    // 数値提案を直接構築。domainと状態の配列サイズを一致させる。
    // [提案] 手動試行では next を自分でコピーする。実際の採否は最後の Session に任せる。
    S::NumericMove move(domain, options);
    std::vector<McmcState> population{{{0}, {0}}}; // 実数1個、離散1個。
    // phase,温度,対象鎖,全鎖ビュー,モデル番号。
    const S::MoveContext ctx{S::Phase::Warmup, 1, 0, population, 1};
    int valid = 0;
    for (int i = 0; i < trials; ++i) {
        // 呼び出し側が現状態のコピーを用意する。
        McmcState next = population[0];
        // 提案比の対数、または候補無効を示す-inf。
        const double ratio = move(population[0], next, rng, ctx);
        // ここでは候補の生成診断だけ。事後分布の標本採取ではない。
        const bool accept = ratio != -INFINITY;
        // 完了した一試行に一回だけ対応するfeedbackを返す。
        move.feedback(accept, ctx);
        // 診断用の状態を進める。
        if (accept) {
            population[0] = std::move(next);
            ++valid;
        }
    }

    std::cout << valid << ' ' << trials << '\n';

    // 最小はreal=2、ID=1。
    auto energy = [](const McmcState& s) {
        return 0.5 * std::pow(s.real[0] - 2, 2) + (s.discrete[0] == 1 ? 0.0 : 1.0);
    };
    // 構築済み部品の型からSession型を指定。
    using Session = S::Session<decltype(energy), S::NumericMove>;

    S::Param param;
    param.seed = seed; // 推定器自身の乱数の初期値。
    // 直接構築。最後のParamは省略すると既定値になる。
    Session session(population, energy, move, param);

    // 本来の推定はSessionの受理判定を使う。
    const auto r = session.solve(S::Budget::for_steps(30'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // 推定した実数と種類ID。
    std::cout << r.state->real[0] << ' ' << r.state->discrete[0] << '\n';
}
```

**出力例**

```text
9260656408219841379 0.391433679198 -1.1137366442 0.0291461268455 1
12 12
1.99998886312 1
```

1行目は64ビット整数、一様乱数、一様乱数の対数、標準正規乱数、0〜6の整数を順に表示します。2行目の最初の数は有効な候補の数です。ここでは候補が有効なら常に進めています。本番で受理される割合をこの数字からは求められません。3行目で初めて推定器の採否判定を使い、目標の実数2、種類1に近づきます。

`NumericMove` を単独で使う場合、現在の状態をコピーしてから候補を作ります。`feedback` は一回の完了した試行に一度です。通常はセッションが両方を担当します。

### 実習29C. 空の結果と大きい状態をログで区別する

25個の変数を0から1の範囲に置き、先頭だけは0を禁止します。通常の結果出力と、調べるときだけ使う診断を分けます。この節では標準エラー出力にも注目してください。

**コード**　`step_29c_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    // 練習用の数値をこの文字列から順に読む。
    std::istringstream input("25");
    using S = McmcEstimator<>; // 結果構造体をそのまま出力できる。
    int d;
    if (!(input >> d)) {
        return 1;
    }

    assert(d >= 1);

    S::Parameters p; // 最初は追加制約に反する0から開始する。
    // Domain内でも別の制約に反することはある。
    for (int i = 0; i < d; ++i) {
        p.real(0, 0, 1);
    }

    // 有限または+infだけを返す。
    auto energy = [](const McmcState& s) -> double {
        // 制約違反を+infで表す。NaNや-infは使わない。
        if (s.real[0] <= 0) {
            return INFINITY;
        }
        // realの各値が0.5から離れる分を採点。
        double e = 0;
        for (double x : s.real) {
            e += (x - 0.5) * (x - 0.5);
        }

        return e;
    };

    // 初期評価はsolveまで遅延する。
    auto session = S::make_numeric_session(p, energy);
    // 新しい評価も遷移も始めない。
    const auto empty = session.solve(S::Budget::for_steps(0));
    // 未評価と制約違反を混同しない。
    const bool budget_only = !empty.state && empty.report.stop == S::Stop::Budget;
    // 初期候補が全て+infなら探索を開始しない。
    const auto failed = session.solve(S::Budget::for_steps(10));
    // 初期評価を終えた上で有限候補がない。
    const bool impossible = failed.report.stop == S::Stop::NoFiniteState;
    McmcState feasible = p.initial(); // 同じ形・同じ範囲の候補を作る。
    // 追加制約を満たす値。
    std::fill(feasible.real.begin(), feasible.real.end(), 0.5);

    // [再開] 有効な初期値を用意し、乱数と探索履歴を初期化する。観測は同じものを使う。
    session.restart(std::vector<McmcState>{feasible});

    // 今度は有限候補から動かせる。
    const auto r = session.solve(S::Budget::for_steps(20));
    // まだ新たな標本はない。
    const auto none = session.sample(S::Budget::for_steps(0), [](const McmcState& s) {
        return s.real;
    });
    // 未計算は空の optional。
    const bool no_statistics = !none.summary.mean() && !none.summary.variance();

    S::Parameters fixed; // 全固定の条件で挙動を確認する別のSession。
    // lower==upperなら値を動かさない。
    for (int i = 0; i < d; ++i) {
        fixed.real(0.5, 0.5, 0.5);
    }
    // 可動変数0なら既定の準備量は0。
    auto fixed_session = S::make_numeric_session(fixed, energy);
    // 同じ状態を2標本記録。
    const auto two = fixed_session.sample(S::Budget::for_steps(2), [](const McmcState& s) {
        return s.real;
    });

    // 確認値。
    std::cout << budget_only << ' ' << impossible << ' ' << r.report.has_estimate << ' '
              << no_statistics << ' ' << two.summary.count() << ' '
              << fixed_session.warmup_remaining() << '\n';
    // Resultはstate、energy、report、revisionを表示。
    std::cerr << empty << '\n' << failed << '\n' << r << '\n';
    // ReportとBestも出力可能。Bestは更新前に使う。
    std::cerr << r.report << '\n' << session.best() << '\n';
    // McmcState単体の出力。配列は先頭20要素まで。
    if (r.state) {
        std::cerr << *r.state << '\n';
    }
    // SampleResultとMomentsの空・非空を確認。
    std::cerr << none << '\n' << two << '\n' << two.summary << '\n';
}
```

**出力例**

```text
1 1 1 1 2 0
```

標準出力の最初の四つは「予算だけで中断」「有限候補なし」「再開後に推定値あり」「標本なしで平均と分散が空」を表します。最後の二つは、全変数を固定しても同じ状態を2件記録でき、残り準備が0という意味です。

`std::cerr` には `Result`、`Report`、`Best`、状態、`SampleResult`、`Moments` が出ます。25個の配列は先頭20個だけ表示され、後ろの5個は省略されます。未計算の平均は `none` です。実行後にも状態を参照したい場合は、`best()` のポインタから必要な値を更新前にコピーします。

### 実習30. 探索、準備、採取を分けて実行する

今度は `Solver engine` に実行段階を直接指定します。`model` と `move` を呼び出し側で保持し、予算は参照で渡します。以下の順序は、先に最良候補も取り出したい場合の一例です。

**コード**　`step_30_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);

    auto predict = [ai, bi](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi];
    };

    auto model = Solver::make_observation_model(
        std::vector<Row>{{0, 1, 0.5}, {1, 3, 0.5}, {2, 5, 0.5}, {3, 7, 0.5}}, predict);

    auto move = Solver::make_numeric_move(p.domain());
    std::vector<McmcState> initial{p.initial()};

    Solver::Param param;
    param.sample_stride = 2;
    Solver engine(param); // Sessionを使わず、評価と変更方法を外で所有する
    auto budget = Solver::Budget::for_steps(30'000);
    engine.reset(initial, model, budget); // 初期評価は遷移数を消費しない
    engine.run(Solver::Phase::Search, model, move, budget);

    const auto best = engine.best();
    if (!best.state) return 1;
    std::cout << best.state->real[ai] << ' ' << best.state->real[bi] << ' ';
    // 下位APIでは準備を自分で行う。param.warmup_stepsによる自動管理はない。
    auto warm = Solver::Budget::for_steps(4'000);
    engine.run(Solver::Phase::Warmup, model, move, warm);
    auto sample_budget = Solver::Budget::for_steps(80'000);
    double sum = 0;
    std::uint64_t count = 0;
    engine.run(Solver::Phase::Sample, model, move, sample_budget,
        [&](const McmcState& s, double, int) {
            sum += model.mean_prediction(4.0, s);
            ++count;
        });
    if (count == 0) return 1;
    std::cout << sum / static_cast<double>(count) << ' ' << count
              << ' ' << sample_budget.remaining_steps << '\n';
}
```

**出力例**

```text
1.99987 1.00025 9.01986 40000 0
```

出力は最良の傾き、切片、入力4の予測平均、採取数、採取予算の残り遷移数です。`reset` は初期状態を登録・評価します。`run` の `Search` が探索、`Warmup` が準備、`Sample` が採取です。標本を使う場合は最後の引数に受け取り関数を渡します。

`engine.run` に準備の自動挿入はありません。間引きは `param.sample_stride` が効きます。最後の0は、参照渡しの予算が実際に消費されたことを示します。Sessionの `solve` や `sample` に渡す予算は値渡しです。

### 実習31. 観測と外部データの変更を通知する

30の呼び出し方で、測定の追加、全行の置換、予測関数が参照する補正値の変更を順に行います。

**コード**　`step_31_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10), bi = p.real(0, -10, 10);
    double correction = 0; // 外部の既知補正値。mainの終わりまで生存する。

    auto predict = [ai, bi, &correction](const double& x, const McmcState& s) {
        return s.real[ai] * x + s.real[bi] + correction;
    };

    auto model = Solver::make_observation_model(std::vector<Row>{{0, 1}, {1, 3}, {2, 5}}, predict);

    auto move = Solver::make_numeric_move(p.domain());
    std::vector<McmcState> initial{p.initial()};
    Solver engine;
    auto budget = Solver::Budget::for_steps(20'000);
    engine.reset(initial, model, budget);
    engine.run(Solver::Phase::Search, model, move, budget);
    budget = Solver::Budget::for_steps(20'000);
    engine.observe(model, std::vector<Row>{{3, 7}}, budget); // 新規行は一度だけ追加
    engine.run(Solver::Phase::Search, model, move, budget);
    budget = Solver::Budget::for_steps(30'000);
    engine.replace_observations(model, std::vector<Row>{{0, 2}, {1, 4}, {2, 6}, {3, 8}}, budget);
    engine.run(Solver::Phase::Search, model, move, budget); // ここではa=2,b=2
    correction = 1;
    budget = Solver::Budget::for_steps(30'000);
    engine.refresh(model, budget); // 外部変更を通知し、古い評価値を無効化
    engine.run(Solver::Phase::Search, model, move, budget); // 今度はa=2,b=1

    const auto best = engine.best();
    if (!best.state) return 1;
    std::cout << best.state->real[ai] << ' ' << best.state->real[bi]
              << ' ' << model.size() << '\n';
}
```

**出力例**

```text
1.99958 1.00075 4
```

置換直後の表示は $2x+2$ です。さらに既知の補正として1を足すと分かったため、残る切片は約1です。出力は傾き、補正を除く切片、観測件数の順です。

- `observe` には新しい行だけ渡します。
- `replace_observations` には置換後の全行を渡します。
- 補正値を外部で変更したら `refresh` で再評価を開始します。参照先が変わったことをエンジンは検出できません。

再評価が終わる前に予算が切れたら、同じモデルと提案で `run` を続けます。追加や変更の通知を繰り返すと、二重登録や再評価のやり直しになります。

### 実習32. 評価式に加えた分だけを通知する

01の倍率の問題で、独自の全体評価に測定を一件足す場合を考えます。保持している候補について、追加後の合計を最初から計算し直す必要がないことがあります。

**コード**　`step_32_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

using Solver = McmcEstimator<>;
using Row = Solver::Observation<double>;

int main() {
    Solver::Parameters p;
    const auto ai = p.real(0, -10, 10);
    std::vector<Row> rows{{1, 2}, {2, 4}};

    auto energy = [ai, &rows](const McmcState& s) {
        double e = 0;
        for (const auto& row : rows) {
            const double r = row.value - s.real[ai] * row.input;
            e += 0.5 * r * r;
        }
        return e;
    };

    auto move = Solver::make_numeric_move(p.domain());
    std::vector<McmcState> initial{p.initial()};
    Solver engine;
    auto budget = Solver::Budget::for_steps(20'000);
    engine.reset(initial, energy, budget);
    const auto ready = engine.run(Solver::Phase::Search, energy, move, budget);
    if (!ready.synchronized || !ready.has_estimate) return 1;
    const Row extra{3, 6};
    rows.push_back(extra); // 以降energyは新しい全体評価を返す
    auto delta = [ai, extra](const McmcState& s) {
        const double r = extra.value - s.real[ai] * extra.input;
        return 0.5 * r * r; // 新しい目的関数−古い目的関数、という増分だけ
    };
    budget = Solver::Budget::for_steps(20'000);
    engine.append_energy(delta, budget);
    // 中断があってもdeltaを再登録せず、新しい全体評価で続行する。
    engine.run(Solver::Phase::Search, energy, move, budget);

    const auto best = engine.best();
    if (!best.state) return 1;
    std::cout << best.state->real[ai] << ' ' << best.energy << ' '
              << std::abs(best.energy - energy(*best.state)) << '\n';
}
```

**出力例**

```text
2 8.68941e-12 0
```

出力は倍率、保持された評価値、全計算との差の絶対値です。最後が0付近なら差分と全計算が整合しています。`append_energy` を呼ぶ前に同期完了と有限候補の存在を確認し、以降に使う全体評価も更新しています。

| 使いたい処理 | 渡す値 |
|---|---|
| 11の `add_observations` | 新しい観測行だけ |
| 25の `candidate` | 候補の総評価値 |
| 32の `append_energy` | 同じ状態に対して、目的関数に新たに足した増分だけ |

`delta` の呼び出し一回は途中で分割されません。時間切れで未評価の候補が残っても、次は更新済みの全体評価で `run` を呼びます。

## 第7部　初めて見る問題を設計から検算まで解く

### 実習33. 試験結果を見ながら挑戦するか決める

**問題**　ある装置の成功確率は固定されていますが、値は分かりません。毎ターン、試験結果を一つ受け取った後で、同じ成功確率の挑戦をするかを決めます。成功なら3点、失敗なら−2点、見送れば0点です。挑戦の有無は今後の試験に影響しません。次の観測として届くのは別に行った試験結果だけです。

**最初に紙の上で決めます。** 試験結果は失敗、成功、成功の順です。各ターンで見送るか挑戦するかを、コードを見る前に考えてください。

| 設計するもの | この問題での決め方 |
|---|---|
| 未知の状態 | 成功確率 $p$ 一つ。0から1 |
| 既知の情報 | 試験の成否。確率を固定すると各試験は独立 |
| 事前情報 | 0から1に一様。事前項の定数を省略 |
| 行損失 | 成功なら $-\log p$、失敗なら $-\log(1-p)$ |
| 集計 | 各標本の成功確率そのものを平均 |
| 出力 | 次に挑戦して得られる平均得点が正なら1 |
| 更新 | 一件追加し、今回の条件で新しく集計。以前の条件で採った標本を混ぜない |

**提出の判断**　成功確率が $p$ なら平均得点は $3p-2(1-p)=5p-2$ です。分布で平均しても、平均確率を5倍して2を引けば求まります。従って確率の平均が0.4より大きければ挑戦します。

**コード**　`step_33_v17.cpp`

```cpp
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;  // 入力は試験番号。成功率は全試験で共通。

    // 共通の成功確率を0から1まで直接動かす。事前密度は区間内で一様。
    S::Parameters p;
    const auto prob = p.real(0.5, 0, 1, 0.15);
    auto predict = [prob](int, const McmcState& s) { return s.real[prob]; };
    auto loss = [](const McmcState&, const Row& row, double chance) {
        return S::bernoulli_loss(row.value, chance);
    };
    S::Param opt;
    opt.warmup_steps = 2'000;
    auto model = S::make_observation_model(std::vector<Row>{}, predict, loss);
    auto fit = S::make_numeric_session(p, std::move(model), opt);

    // 行動の結果とは無関係に、毎回一つの試験結果が届く。
    const std::array<int, 3> trials{0, 1, 1};
    int successes = 0;
    for (int i = 0; i < 3; ++i) {
        successes += trials[i];
        fit.add_observations({Row{i, static_cast<double>(trials[i])}});
        // 観測が増えるたびに、現在の条件だけで標本を集め直す。
        const auto r = fit.sample(S::Budget::for_steps(62'000),
            [prob](const McmcState& s) { return s.real[prob]; });
        if (!r.summary.mean()) return 1;

        // 成功なら+3、失敗なら-2、見送りなら0。
        const double chance = *r.summary.mean();
        const double reward = 3 * chance - 2 * (1 - chance);
        const double exact = (successes + 1.0) / (i + 3.0);  // この設定だけで使える検算式。
        std::cout << i + 1 << ' ' << chance << ' ' << exact << ' '
                  << reward << ' ' << (reward > 0) << ' ' << r.summary.count() << '\n';
    }
}
```

**出力例**

```text
1 0.332002 0.333333 -0.339989 0 60000
2 0.499772 0.5 0.49886 1 60000
3 0.599359 0.6 0.996797 1 60000
```

**結果を検算する**　この小問は成功確率に一様な事前分布を置き、全試験で確率が共通という条件です。この条件なら、成功数を $s$、試験回数を $n$ として、次の成功確率を $(s+1)/(n+2)$ で厳密に計算できます。これは初めに成功と失敗が一つずつあるように数える式です。別の事前分布や試験ごとに成功率が違う問題には、この式をそのまま使えません。

| 届いた記録 | 成功数 | 厳密な予測確率 | 平均得点 | 行動 |
|---|---:|---:|---:|---|
| 失敗 | 0 | $1/3$ | 約−0.33 | 見送り |
| 失敗、成功 | 1 | $1/2$ | 0.5 | 挑戦 |
| 失敗、成功、成功 | 2 | $3/5$ | 1 | 挑戦 |

各出力行はターン、推定確率、検算用の厳密値、推定得点、行動、標本数です。一行目の平均得点が負で、続く二行が正になることを確認します。各回の62,000遷移のうち2,000が準備なので、標本は各回60,000件です。

**自分で変えてみる**　失敗の減点を2から4へ替えると判断の境界は $4/7$ です。二回目は見送り、三回目は挑戦になります。測定が同じであれば、得点の変更で変えるのは行動を決める式だけです。

**応用**　難易度によって成功率が変わるなら、17のロジットを使い、試験ごとの難易度を `input` に入れます。今回挑戦する難易度で計算した確率を標本ごとに平均します。挑戦結果も将来の観測に使えるなら、その追加の結果も一度だけ登録し、情報を得る価値まで考えるかを問題の目的に合わせて決めます。

## 第8部　自分で書く関数の設計と実装

観測記録から、直接は見えない値を知りたいとします。例えば、何度か試験をして成功と失敗を記録したとき、知りたいのは「この装置は何型か」かもしれませんし、「次も成功する確率はどのくらいか」かもしれません。使う記録が同じでも、最後にソルバーから受け取るものは変わります。

最初に決めるのは、**何を仮に決めれば観測を説明できるか**です。その値を一組まとめたものを「状態」と呼びます。ソルバーは状態を少しずつ替えながら、各状態が観測をどれだけ説明できるかを、原則として小さいほどよい一つの数 `energy` で比べます。

- **一組の答えを選ぶ**なら `solve` を使います。ソルバーが採点した中で、総点が最も小さかった状態を受け取ります。
- **複数の可能性を残して答える**なら `sample` や `sample_each` を使います。状態を確率的に更新しながら記録した一組一組を「標本」と呼びます。例えば機種ごとに違う成功率を、機種のもっともらしさに応じて平均できます。

### 関数名と、実装中の疑問から引く

どの項目にも、前提となる問題、ソルバーが実際に使う値、単独で動くコード、出力の読み方があります。初めてならC01から、評価の順番を調べるならC00から読めます。右端の列には、同じ考え方や応用を試せる実習を挙げました。節番号の直後に半角ピリオド `.` を付けてページ内検索すると、本文の見出しに移れます。

| 知りたいこと | 自分で書く関数 | 節 | 関連する実習 |
|---|---|---|---|
| 一回の評価でどの関数が何回呼ばれるか | `prior`、`predict`、`loss` の組み合わせ | C00 | 04B |
| 未知の値を仮定したら、何が測れるはずか | `predict` | C01 | 01〜03、08、20 |
| 測定とのずれを一行ずつどう採点するか | `loss` | C02 | 15、19、19B |
| 観測だけでは決めにくい値に、別の知識をどう使うか | `prior` | C03 | 06、06B、16B、18B |
| 採点用の数値を成功確率に戻すのはいつか | 損失型の `mean` | C04 | 17、18、21B |
| 全行が参照する表をどう渡すか | `Context` 付きの `predict`、`prior` | C05 | 13 |
| 登録済みの情報を訂正すると、前の答えはどうなるか | `update_model` に渡す `edit` | C06 | 12、13 |
| 標本ごとに何を計算してから平均するか | `sample` に渡す `project` | C07 | 21、21B、33 |
| 棄却されたときにどの状態を記録するか | `sample_each` に渡す `emit` | C08 | 22、23、23B |
| 一つ前の観測に依存する損失をどう書くか | `model(state)`、`evaluate(state)` | C09 | 24 |
| 提案で変わった部分だけ計算したら何を返すか | モデルの `candidate` | C10 | 25 |
| 新しい測定の分だけをどう足すか | `append_energy` に渡す `delta` | C11 | 32 |
| 範囲外の候補を引いたらやり直してよいか | `symmetric_move` に渡す関数 | C12 | 26、27 |
| 特定の候補を多く引くとき、偏りをどう補正するか | `hastings_move` に渡す関数 | C13 | 28 |
| 探索温度に応じて動かし方をどう変えるか | 直接渡す `propose` | C14 | 29、30 |
| 提案が実際に採用されたか、いつ分かるか | 提案型の `feedback` | C15 | 29B |
| 最初の状態の設定ミスをいつ調べるか | 提案型の `validate` | C16 | 23、29 |
| 標本を記録する前の準備回数をどう決めるか | 提案型の `warmup_size` | C17 | 21、30 |
| 自作の状態が結果にどう表示されるか | `operator<<` | C18 | 29C |

**二種類のコードの読み方**

- **ソルバー内部の流れ（疑似コード）** は呼び出す側です。最初のコメントに、ヘッダ内で対応する関数名を示します。C++に近い形で処理順を表し、変数名を短くして、型の判定や時間管理などは説明に必要な部分に絞りました。説明用の断片なので、手元に書き写す必要はありません。
- **実行例** は利用者が書く側です。ファイル名の直後にある `#include` から `main` の終わりまでを一つだけコピーして使えます。疑似コードと同名の関数を見つけたら、どの引数を受け取り、戻り値がどこへ渡るかを照らし合わせてください。

**実行方法**　試したい実行例を `demo.cpp` として保存し、`mcmc_estimator_v17.hpp` と同じディレクトリで `g++ -std=c++20 -O2 demo.cpp -o demo`、`./demo` の順に実行します。標準入力は不要です。出力例には実行結果を載せています。確率の推定値や乱数に依存する回数には幅があります。

### 一つの候補が作られてから、答えに反映されるまで

例えば、機械の目盛りが見えず、試運転の記録から目盛りを推定する問題を考えます。目盛りの候補は0、1、2の三つです。今は1だと仮定しており、次に2を試します。以下の三つの「状態」を区別すると、どの関数に何が渡るのかが分かります。

| 呼び名 | この例の値 | 意味 |
|---|---|---|
| 現在の状態 | 1 | 次にどこから動くかの出発点。移動を断れば1のまま |
| 提案された状態 | 2 | 今回だけ試す仮の答え。採点後も採用されるとは限らない |
| 最良の状態 | これまでで総点が最小の目盛り | `solve` の答えに使うため、現在の状態とは別に保存しているもの |

`make_numeric_session` で作ったセッションは、候補とその点数を保持し、後で探索を続けられるオブジェクトです。最初の実行時に開始状態を採点して、その総点を保存します。

**ソルバー内部の流れ（疑似コード）**

`solve` と `sample` に共通する内部関数 `run` から、一回の試行を取り出します。`cur` は今の目盛り、`now` はその総点、`best` と `best_energy` はこれまでの最良の目盛りと総点です。ここでは一つの開始状態から左右の移動を同じ確率で提案し、採取中は毎回記録します。`ctx` は、今の処理段階、温度、どの探索系列を動かしているかなどを持つ実行情報です。

```cpp
// 疑似コード　run で候補を一つ試す
// 1. 現在の目盛り1を残し、コピーの方を2に変えてみる。
auto next = cur;
const double ratio = propose(cur, next, rng, ctx);
const double log_u = rng.log_uniform();     // 移動するかの判定に使う乱数の対数
bool accepted = false;

if (ratio != -INFINITY) {                   // 無効な提案なら採点を省く
    // 2. 候補の総点を求める。観測モデルの中身はC00〜C03で追う。
    const double score = evaluate(next);
    accepted = log_u <= (now - score) / ctx.temperature + ratio;

    // 3. 最良記録の更新と、現在地の更新は別々に判定する。
    if (score < best_energy) {
        best = next;
        best_energy = score;
    }
    if (accepted) {
        cur = next;
        now = score;
    }
}

// 4. 棄却した回もここまで進む。
if (has_feedback) propose.feedback(accepted, ctx);
if (ctx.phase == Phase::Sample) emit(cur, now, ctx.chain);
```

**どこを見るか**

- `propose` は次に試す目盛りを `next` に書きます。戻り値の `ratio` は提案の偏りを補正する対数比で、ここでは有効なら0、無効なら負の無限大です。数値変数なら標準の提案を使えます。自作するときはC12〜C14を参照してください。
- `evaluate` は一組の候補を採点する処理をまとめた名前です。観測モデルでは `prior` の点数に、`predict` と `loss` で求めた各行の点数を重み付きで足します。
- `has_feedback` は、提案側に結果の通知先があることを表します。`feedback` が受け取る `accepted` は、提案を採用したかを表す真偽値です。

`solve` はこの試行を予算の範囲で繰り返し、最良の `best` と `best_energy` を結果に含めます。`sample` の場合、準備が終わると `emit` の先で `project(cur)` を集計します。**記録するのは採否を決めた後の `cur`** です。採取間隔を空ける場合の判定はC08で扱います。

**なぜ区別が必要か**　これまでで最良の目盛り1の総点が3、試したい目盛り2の総点が4だとします。ソルバーには、少し悪い場所を経由してほかの場所も試せるように、点数の悪化をどの程度許すかを決める「温度」があります。標本を採る間の温度は1です。目盛り1から2、2から1を提案する確率が等しいとき、採取中に1から2への提案を受け入れる確率は $\exp(3-4)\approx0.368$ です。2に移った回には、最良は1のままでも、標本として渡るのは2です。逆に、向きによって提案確率が違う場合には、点数が改善しても移動が棄却されることがあります。その場合でも、評価を終えた候補が最小点を更新していれば、ソルバーはそれを最良として保存します。

**どこまで自分で書くか**　実数や整数で表せる未知量と、誤差の幅が分かっている測定記録があるなら、まず `predict` だけ書いてみてください。測定に特別な癖があれば `loss`、観測以外の根拠があれば `prior` を加えます。全体を一度に採点したい場合や、順列のように候補の作り方も独自に決めたい場合には、8.4以降を使います。

### 8.1　観測を一行ずつ使う

#### C00. 何が何回呼ばれるかを、観測の追加前後で調べる

**目的**　自分の採点式が意図した回数だけ使われているか確かめます。観測が三件あるとき、未知の値そのものに対する評価も三回加わるのでしょうか。後から四件目が届いたら、全ての関数が最初から呼び直されるのでしょうか。

**例題**　ある店の代金は、注文ごとの固定費1円と、品物一個あたりの単価に個数を掛けた金額の合計です。単価だけが分かりません。別の資料には、同種の商品は平均2円、標準偏差1円とあります。レシートの測定誤差も標準偏差1円とします。

ここでは単価3円という仮説の採点だけを調べます。ソルバーが別の単価を試さないよう、登録時の下限と上限を共に3にします。下表で「重み」は、その行の損失を何倍して加えるかを表します。標準偏差が1のとき、この例の正規損失はずれの二乗の半分です。

| 採点の対象 | 計算 | 加える値 |
|---|---|---:|
| 単価そのもの | 別資料の中心2と仮説3の差は1 | 0.5 |
| 1個で5円、重み2 | 予測4円。ずれ1円の損失0.5を2倍 | 1 |
| 2個で7円、重み1 | 予測7円。実測と一致 | 0 |
| 3個で999円、重み0 | 故障した測定として無視 | 0 |
| 後から追加する4個で14円、重み1 | 予測13円。ずれ1円 | 0.5 |

**ソルバー内部の流れ（疑似コード）**

`make_observation_model` で行と関数を、`make_numeric_session` で開始状態を登録します。ここまでは採点しません。初回の `solve` で `synchronize` が未採点の状態を見つけ、`evaluate_some` を通して観測モデルの `add_terms` に渡します。

`next_term` は次に計算する項の番号です。0番は事前項、1番からは観測なので、項番号1が配列の `rows[0]` に対応します。`sum` はそれまでの合計です。

```cpp
// 疑似コード　synchronize と add_terms で処理済みの項を飛ばす
// 初回は next_term = 0, sum = 0 から始める。
// 3行分の採点を終えた同じ候補に1行追加する場合は 4, 1.5 から始める。
if (next_term == 0) {
    sum = prior(state);                    // 単価3円なら0.5
    ++next_term;
    ++report.terms;
}
while (next_term <= rows.size() && sum < INFINITY) {
    const auto& row = rows[next_term - 1];
    ++next_term;
    ++report.terms;                        // 重み0でも走査した項に数える
    if (row.weight == 0) continue;

    const auto y = predict(row.input, state);
    sum += row.weight * loss(state, row, y);
}
```

**同じコードを二度たどる**　初回は `prior` を通り、1〜3番を走査します。3番は重み0なので `continue` で次に進みます。二度目は4番から始まるため、事前項も既存の三行も通りません。実装では `report.terms` に処理した項数をまとめて加えます。

この再利用ができるのは、この例のように全ての開始状態の採点が済み、有限の総点を持つ候補があり、行を末尾に追加したときです。通常の探索で別の単価を試すときは、その単価で過去の行も採点し直します。

**実行例**　`c00_v17.cpp`

```cpp
// 一つの候補を固定し、観測の追加前後で呼び出しを数える。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;
    S::Parameters p;
    const auto a = p.real(3, 3, 3);  // 手計算のため単価を3に固定
    int priors = 0, predictions = 0, losses = 0;
    auto predict = [&](double x, const McmcState& s) {
        ++predictions;
        return s.real[a] * x + 1.0;  // 固定費は1
    };
    auto loss = [&](const McmcState&, const Row& r, double y) {
        ++losses;
        return S::gaussian_loss(r.value, y, r.scale);
    };
    auto prior = [&](const McmcState& s) {
        ++priors;
        return S::gaussian_loss(s.real[a], 2.0, 1.0);
    };

    // 個数、請求額、標準偏差、重み。故障した最後の測定は重み0。
    std::vector<Row> rows{{1, 5, 1, 2}, {2, 7, 1, 1}, {3, 999, 1, 0}};
    auto model = S::make_observation_model(std::move(rows), predict, loss, prior);
    auto fit = S::make_numeric_session(p, std::move(model));
    auto inspect = [&] {
        const auto r = fit.solve(S::Budget::for_steps(1));
        std::cout << r.energy << ' ' << priors << ' ' << predictions
                  << ' ' << losses << ' ' << r.report.terms << '\n';
    };
    inspect();
    fit.add_observations({{4, 14, 1, 1}});
    inspect();  // 関数の回数は累計、terms は今回分
}
```

**出力例**

```text
1.5 1 2 2 4
2 1 3 3 1
```

**出力を読む**　左から、総点、`prior`、`predict`、`loss` の累計呼び出し回数、今回の `report.terms` です。

- 最初の総点は $0.5+1+0=1.5$ です。事前項1個と観測3行を走査したので、`terms` は4です。重み0の行は走査しても、予測と損失の呼び出しは省きます。
- 二度目の総点は $1.5+0.5=2$ です。事前項は累計1回のまま、予測と損失が一度ずつ増え、今回の `terms` は1です。

**一回試す予算なのに、なぜ新しい候補の評価がないのか**　この例の `for_steps(1)` は提案を一回まで許します。最初の状態を採点する作業はその一回に含まれません。動かせる変数が一つもないので、標準の提案は無効を返し、既に計算した点数をもう一度計算せずに終わります。

**自分の問題での使い方**　まず一組の候補を紙に書き、同じ状態をセッション構築前に `model(state)` で直接採点しても検算できます。観測の訂正や共有データの編集では古い総点を使えず、全体を再評価します。同じ評価が期限で中断されて続きから再開される場合には、処理済みの項は足し直しません。回数を数えるための変数が、関数の返す値に影響しないようにします。

#### C01. predict　仮の答えを、観測値と比べられる値に変える

**目的**　`predict` に書くのは「未知の値が仮にこれなら、この条件でどんな結果になるか」という計算です。未知の値の候補はソルバーが作ります。自分で書くのは、候補から結果へ進む方向の式です。ソルバーは、その結果と実測値との食い違いを全記録について合計し、合計が小さくなる候補を探せます。

**例題**　配送料を見積もるプログラムを作ります。この配送会社では、荷物一つを送るたびに100円かかり、さらに走行距離1 kmごとに一定の金額が加わります。初めの100円が基本料金、1 kmごとに加わる金額が単価です。単価は0〜50円の整数ですが、料金表が手元にありません。

以前の伝票には1 kmで120円、2 kmで140円とあります。**知りたいのは単価と、これから3 km先に送るときの料金**です。

| 情報 | この問題での値 | コードのどこに置くか |
|---|---|---|
| 以前の注文ごとに違う条件 | 距離1 km、2 km | 各行の `input`。`predict` の第1引数 `km` になる |
| 以前に実際に起きたこと | 請求額120円、140円 | 各行の `value`。後で損失の計算に使う |
| 全注文に共通する未知の答え | 1 kmあたりの単価 | 状態 `s` の整数成分。単価を登録して返された添字 `rate` で読む |
| 仮の単価から計算できること | その距離で請求されるはずの金額 | `predict(km, s)` の戻り値 |
| これから予測したい条件 | 距離3 km | 推定後に `prediction` に渡す。架空の観測行は作らない |

**どこに渡すか**　`p.integer(10, 0, 50)` が返す `rate` は値を取り出すための添字です。試している単価そのものは `s.discrete[rate]` から読みます。`make_observation_model` の第2引数に `predict` を渡せば、どの行の距離とどの候補を組み合わせるかはソルバーが決めます。

**ソルバー内部の流れ（疑似コード）**

同じ `predict` に二つの呼び出し元があります。`solve` の途中では過去の伝票を一行ずつ読み、推定後の `prediction` では利用者が指定した距離だけを使います。この例の行は全て重み1、標準偏差1で、事前項は0です。

```cpp
// 疑似コード　add_terms と prediction から同じ予測を使う
// solve の途中。仮の単価を持つ一組の状態 s を採点する。
double evaluate(const State& s) {
    double sum = 0;
    for (const auto& row : rows) {
        double yen = predict(row.input, s);  // 距離だけを渡す。請求額はまだ使わない
        double error = yen - row.value;      // ここで初めて請求額と比べる
        sum += 0.5 * error * error;
    }
    return sum;                              // ソルバーが比べる点数
}

// 推定後。利用者が prediction(3.0, best) を呼んだとき。
double prediction(double km, const State& s) {
    return predict(km, s);                   // 円のまま返す
}
```

初期値の単価10円では、`predict(1, s)` と `predict(2, s)` が110円と120円を返します。実測は120円と140円なので、総点は $(10^2+20^2)/2=250$ です。単価20円を試すと予測が120円と140円になり、総点は0です。

`solve` は総点が最小だった状態を `r.state` に入れます。そこで利用者が `fit.model().prediction(3.0, best)` を呼ぶと、単価20円の状態で `predict` が一度だけ動き、160円が返ります。3 kmの実測値は必要ありません。

**実行例**　`c01_v17.cpp`

```cpp
// 既知の配送記録から1 kmの単価を推定し、未測定の距離で予測する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;
    std::vector<Row> rows{{1, 120}, {2, 140}};  // 距離km、請求額円

    S::Parameters p;
    const auto rate = p.integer(10, 0, 50);  // 初期値10、下限0、上限50
    auto predict = [rate](double km, const McmcState& s) {
        const double yen_per_km = static_cast<double>(s.discrete[rate]);
        return 100.0 + yen_per_km * km;
    };

    auto model = S::make_observation_model(std::move(rows), predict);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(2000));
    if (!r.state) return 1;

    // 探索後は最良の単価を使い、まだ記録のない3 kmの料金を求める。
    const auto& best = *r.state;
    std::cout << best.discrete[rate] << ' ' << r.energy << ' '
              << fit.model().prediction(3.0, best) << '\n';
}
```

**出力例**

```text
20 0 160
```

**出力を読む**　順に、推定した単価20円、過去の伝票に対する総点0、将来の請求額160円です。初期値の10円は最初に試す場所で、答えを10円に近づける根拠には使いません。

**設計のコツと注意点**

- 結果の列を隠しても計算できる式か確認します。例えば伝票に書かれた請求額そのものを `input` に入れると、未測定の3 kmの注文で同じ計算ができなくなります。
- 基本料金も不明なら、もう一つの未知変数として登録します。単価と基本料金を別々に決めるには、異なる距離の記録が必要です。
- 探索後の `prediction` からも呼ぶ場合は、読み取り専用のモデルから呼べるようにします。通常のラムダはそのまま使えます。自作の構造体なら `operator()` の末尾に `const` を付けます。
- 重み0の行や、禁止条件で既に評価を打ち切った後の行では呼ばれません。毎回呼ばれることを前提に、関数の中で外部の状態を進めないようにします。

**損失を替えたら何を返すか**　採点に渡す値をそのまま読み出すのが `prediction` です。`mean_prediction` では、一組の仮説に対する測定値の平均を読み出せます。

| 損失 | `predict` が返す値 | `mean_prediction` で得る値 |
|---|---|---|
| `Gaussian`、`Huber` | 予測した測定値の中心。配送料の例なら円 | 同じ値 |
| `BernoulliLogit` | 成功確率 $p$ と失敗確率の比の自然対数 $\log(p/(1-p))$ | 成功確率 $p$ |
| `PoissonLogMean` | 平均件数 $\lambda$ の自然対数 $\log\lambda$ | 平均件数 $\lambda$ |
| 自分で作った損失 | その損失で受け取れる値。配列や構造体も可 | 損失の型に `mean` がある場合だけ、その変換結果 |

#### C02. loss　予測と実測の食い違いを一件ずつ採点する

**目的**　`loss` は一件の記録について、目の前の候補がどの程度その記録に合わないかを数値にします。どのようなずれを重く扱うかで、ソルバーが選ぶ答えが変わります。

**例題**　一つの部品の本当の重さを整数グラムで答えます。三回量ったところ9 g、10 g、29 gと表示されました。二回目は精度の高い計器なので重みを2、他は1とします。一度だけの大きな誤差に答えが引っ張られすぎるのを避けるため、ここでは誤差の絶対値の重み付き合計を最小にします。

**どこに渡すか**　観測列 `rows` と予測関数 `predict` に続け、`make_observation_model(rows, predict, loss)` の第3引数に渡します。この例で `loss` が返すのはグラム単位のずれです。全行に共通する未知の重さは状態 `s` に入っています。実測値は `r.value` で読みます。

**ソルバー内部の流れ（疑似コード）**

観測モデルの `add_terms` が一行を処理する部分です。`s` は部品の重さを仮に決めた状態、`r` は測定記録一行です。同じ部品を三回量ったので、どの測定番号でも `predict` は同じ重さを返します。

```cpp
// 疑似コード　add_terms で一行の損失に重みを掛ける
// 例として、仮の重さ14 gで2回目の記録を読む。
if (r.weight > 0) {
    const auto predicted = predict(r.input, s);    // 14 g
    const double penalty = loss(s, r, predicted);  // |10 - 14| = 4
    sum += r.weight * penalty;                     // 2 × 4 = 8 を加算
}
```

自分で書く `loss` の仕事は `penalty` までです。ここで8を返すと、その次の行でさらに2倍され、16点を加えることになります。全ての行を足した総点を、ソルバーが移動の採否と最良候補の比較に使います。

| 仮の重さ | 9 gの寄与 | 10 gの寄与 | 29 gの寄与 | 総点 |
|---|---:|---:|---:|---:|
| 14 g | 5 | 8 | 15 | 28 |
| 10 g | 1 | 0 | 19 | 20 |

**実行例**　`c02_v17.cpp`

```cpp
// 一つの真の重さを、信頼度の違う3回の測定から求める。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;
    // 測定番号、表示g、未使用の尺度、重み。中央の記録を2倍重視する。
    std::vector<Row> rows{{0, 9, 1, 1}, {1, 10, 1, 2}, {2, 29, 1, 1}};
    S::Parameters p;
    const auto mass = p.integer(14, 0, 40);
    auto predict = [mass](int, const McmcState& s) {
        return static_cast<double>(s.discrete[mass]);  // どの回も同じ物を測った
    };
    auto loss = [](const McmcState&, const Row& r, double predicted) {
        return std::abs(r.value - predicted);  // ここでは重みを掛けない
    };
    auto model = S::make_observation_model(std::move(rows), predict, loss);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(2000));
    if (!r.state) return 1;
    std::cout << r.state->discrete[mass] << ' ' << r.energy << '\n';
}
```

**出力例**

```text
10 20
```

**出力を読む**　最初が推定値10 g、次が総点20です。試しにモデル構築時の第3引数を `S::Gaussian{}` にすると、誤差の二乗が効きます。重み付き平均は $(9+2\cdot10+29)/4=14.5$ なので、整数の14と15が同点になります。三件の測定値が同じでも、採点の基準によって答えが変わります。

**設計のコツと注意点**

- `loss` の戻り値には `weight` を掛けません。重みは有限の非負値です。0なら予測と採点を省略します。独自の行型に `weight` がなければ1です。
- 既知の標準偏差で測定するなら、標準の `Gaussian{}` だけで済みます。誤差の幅も推定するなら、状態から正の幅 `sigma` を取り出し、`S::gaussian_loss(r.value, predicted, sigma)` とします。例えば測定ごとに誤差の目安 `r.scale` だけが既知で、全測定に共通の補正倍率の自然対数を `u` と置いたなら、`sigma = r.scale * std::exp(u)` と計算できます。`gaussian_loss` は二乗項と $\log\sigma$ を含みます。二乗項だけにすると幅を大きくするほど有利になります。
- この例の絶対誤差では `scale` は自動で使われません。標準の `Gaussian` と `Huber` の場合は、観測モデルが尺度の対数を再利用して等価な損失を直接計算します。
- 一つの答えを選ぶだけなら、全ての総点を同じ正の倍率で拡大しても最小点は同じです。標本の出現率を確率として使う場合は、その倍率によって分布の広がりが変わります。測定の誤差がどの単位でどの程度起きるかまで決めてください。

#### C03. prior　観測に加えて、候補自体について分かっていることを使う

**目的**　観測記録が少ないと、複数の候補が同じ記録をうまく説明できることがあります。そんなとき、今回の記録とは別に「この値の近くが多い」「この種類の出荷数が多い」「この組み合わせはあり得ない」と分かっていれば、それを候補の評価に反映できます。`prior` は、この事前知識だけから一組の候補に付ける点数を返す関数です。

**まず考える小問**　小箱と大箱を一つずつ台に載せたら、合計6 kgでした。知りたいのはそれぞれの重さです。小箱2 kgと大箱4 kgでも、どちらも3 kgでも、予測した合計は6 kgです。何度計算しても、この測定だけでは二つを区別できません。

ところが、別の製造記録から「小箱は2 kgの近くが多い」と分かっていたらどうでしょう。合計6 kgという情報をそのまま使いながら、小箱が2 kgに近い候補を優先できます。以下では、その優先度をどこで、どの程度効かせるかを決めます。候補の総点は小さいほど有利です。

- 小箱が2 kgに近いほど自然だと考える場合は、例Aで中心と幅の決め方を扱います。
- 種類ごとの割合が分かっている場合は、例Bで事前情報が答えを変える様子を確かめます。
- 複数の未知量どうしの関係を知っている場合は、例Cで片方しか測れない問題を解きます。

**どこに渡すか**　`S` を `McmcEstimator<>` の別名とすると、`S::make_observation_model(rows, predict, S::Gaussian{}, prior)` の第4引数です。第3引数は各測定を採点する損失です。`prior` を省略すると事前項は常に0です。

**ソルバー内部の流れ（疑似コード）**

`solve` や `sample` で、小箱と大箱の重さを一組にまとめた `state` を最初から採点する場面です。観測モデルの `add_terms` で、**観測を読むループの外**にあるのが `prior` です。

```cpp
// 疑似コード　add_terms で一組の総点を求める
double evaluate(const State& state) {
    double sum = prior(state);              // 一組につき一度。まだ測定を読まない
    if (sum == INFINITY) return INFINITY;   // 禁止した組なら予測にも進まない

    for (const auto& row : rows) {
        if (row.weight == 0) continue;
        const auto y = predict(row.input, state);
        sum += row.weight * loss(state, row, y);
        if (sum == INFINITY) break;
    }
    return sum;                             // 事前項を含む総点
}
```

ここでは一行の損失計算を `loss(state, row, y)` と書きました。実際の `Gaussian` と `Huber` では、尺度の対数を再利用しながら同じ点数を内部で直接計算します。

禁止条件で `prior` が正の無限大を返したら、`predict` を一度も呼ばずにその候補の採点を終えます。提案された候補なら棄却されます。

`run` は、この関数が返した総点を移動の判定と最良候補の比較の両方に使います。`solve` の答えとして残るのは、採点した中で最も総点の小さい組です。`sample` では、この総点が各候補にどれだけ長く滞在するかに影響します。例Aで、実際の点差を移動確率に直すところまで追います。

`prior` の戻り値は小さいほど有利な点数です。出現確率をそのまま返すと、まれなものほど有利になってしまいます。例Bでは出現確率の負の対数を使ってこの向きをそろえます。

一組の状態を $s$、その総点を $E(s)$、事前項を $R(s)$、観測の行数を $N$ とします。第 $i$ 行の損失を $\ell_ {i}(s)$、重みを $w_ {i}$ とすると、ソルバーが比較する値は次の通りです。

$$E(s)=R(s)+\sum_ {i=1}^{N}w_ {i}\ell_ {i}(s)$$

**何回加わるか**　観測が0件なら総点は事前項だけです。100件なら事前項1個に最大100行の損失が加わります。各行の重みは事前項には掛かりません。既に事前項を計算した評価の再開時や、新着行だけを追加採点できるときは、以前の合計に事前項が入っているので再度加えません。一方、別の候補を最初から採点するときは、その候補自身の事前項を求めます。

##### 例A　連続値の中心、強さ、禁止条件を決める

**問題設定**　小箱と大箱の合計が6 kgと測れました。小箱の重さを $a$、大箱を $b$ とし、それぞれ0〜6 kgです。製品の仕様では小箱が大箱より重くなることはありません。別の製造記録では、小箱の重さは平均2 kg、標準偏差0.5 kgの正規分布で近似できます。合計を量る台の測定誤差の標準偏差は1 kgです。

| 問題文の情報 | 実装する場所 | 理由 |
|---|---|---|
| 0〜6 kg | `p.real` の上下限 | 各変数だけで判定できる範囲 |
| 小箱が大箱より重いことはない | `prior` の禁止判定 | 二つの未知量を見ないと判定できない |
| 小箱は2 kg付近に多い | `prior` の有限な損失 | 材料のばらつきがあるので、2 kg以外も許す |
| 小箱と大箱を載せて6 kg | 1件の観測 | 候補ごとに予測した合計と比べる |
| とりあえず2 kgと4 kgから試す | `p.real` の初期値 | 探索の出発点。別の候補を評価するときの優先度には入らない |

**設計**　小箱が中心から標準偏差何個分ずれたかを $z=(a-2)/0.5$ で測ります。正規分布の密度は $\exp(-z^2/2)$ に比例するので、負の自然対数を取ると中心からの点数の増分は $z^2/2$ です。これを直接書く代わりに、`S::gaussian_loss(a, 2.0, 0.5)` が使えます。最初の引数には評価したい未知の値を渡します。

**実行例**　`c03a_v17.cpp`

```cpp
// 小箱と大箱の合計だけが分かる。小箱の別資料を使って候補を区別する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;
    S::Parameters p;
    const auto a = p.real(2, 0, 6);  // 小箱の重さkg
    const auto b = p.real(4, 0, 6);  // 大箱の重さkg
    auto predict = [a, b](int small_boxes, const McmcState& s) {
        return small_boxes * s.real[a] + s.real[b];  // 大箱は毎回1個
    };
    auto prior = [a, b](const McmcState& s) {
        if (s.real[a] > s.real[b]) return std::numeric_limits<double>::infinity();
        return S::gaussian_loss(s.real[a], 2.0, 0.5);
    };

    std::vector<Row> rows{{1, 6}};  // 小箱1個と大箱1個を測って6 kg
    auto data_only = S::make_observation_model(rows, predict);
    auto model = S::make_observation_model(rows, predict, S::Gaussian{}, prior);

    // 二つの候補を直接採点。行の損失だけの場合と、事前項を加えた場合。
    McmcState first = p.initial(), second = first;
    second.real[a] = 3;
    second.real[b] = 3;
    std::cout << data_only(first) << ' ' << data_only(second) << '\n';
    std::cout << model(first) << ' ' << model(second) << '\n';

    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(2000));
    if (!r.state) return 1;
    std::cout << r.state->real[a] << ' ' << r.state->real[b] << '\n';
}
```

**出力例**

```text
0 0
-0.693147 1.30685
2 4
```

**出力を読む**

| 行 | 左の値 | 右の値 | 何を比較したか |
|---|---:|---:|---|
| 1行目 | 2 kgと4 kgの総点は0 | 3 kgと3 kgの総点は0 | 測定だけ。どちらも合計6 kg |
| 2行目 | 2 kgと4 kgの総点は約−0.693 | 3 kgと3 kgの総点は約1.307 | 事前項を含む総点。後者が2だけ不利 |
| 3行目 | 小箱が2 kg | 大箱が4 kg | `solve` が選んだ一組の内訳 |

2行目で負の値が出るのは、`gaussian_loss` が二乗項に $\log 0.5$ を足すためです。重要なのは点差です。小箱3 kgは中心から標準偏差の2倍だけ離れているので、 $2^2/2=2$ の差が付きます。小箱4 kg、大箱2 kgの候補は合計が一致しても禁止条件で除外されます。

**ソルバー内部の流れ（疑似コード）**　その2点は移動にどう効くか

総点を計算した後、`run` は「今の組を替えるか」を決めます。ここでは二つの箱の合計を保ち、2 kgと4 kgから両方3 kgへの提案と、その逆の提案が等確率だとします。標本を採るときの温度は1です。この条件では、採用の判定が次のように簡単になります。`cur` が現在の組、`next` が提案された組です。

```cpp
// 疑似コード　run で移動を判定する。温度1、対称な提案の場合
// 現在の総点 now は採点済み。提案 next は小箱3 kg、大箱3 kg。
const double log_u = rng.log_uniform();   // 0 < U <= 1 の乱数の自然対数
const double score = evaluate(next);     // prior と測定の両方を含める
if (log_u <= now - score) {
    cur = next;
    now = score;
}
```

事前項がなければ点差は0で、`log_u` は必ず0以下なので毎回移ります。事前項を入れると、`now - score` は $-0.693-1.307=-2$ です。例えば、乱数が0.5ならその自然対数は約−0.693で、−2より大きいため棄却します。乱数が0.1なら約−2.303なので採用します。

移る確率は $\exp(-2)\approx0.135$ になります。逆に両方3 kgから2 kgと4 kgへ戻る提案では右辺が2なので、必ず移ります。これは特定の提案が出た後の判定を取り出した例です。実行例の標準提案では、ほかの重さも試します。

**どの程度強くするか**　標準偏差をどう選ぶか迷ったら、同じ候補が測定何件分の不利を負うか比べます。測定誤差の標準偏差が1 kgなら、予測が1 kg外れたときの損失は0.5です。

| 小箱の事前分布の幅 | 2 kgから3 kgへ動かしたときに増える点数 | 1 kg外した測定に換算 |
|---|---:|---:|
| 0.5 kg | 2 | 4件分 |
| 1 kg | 0.5 | 1件分 |
| 2 kg | 0.125 | 0.25件分 |

幅0.5 kgの場合、小箱3 kgの候補が2 kgの候補に勝つには、他の観測の損失が合計で2より大きく改善する必要があります。これが事前情報と観測のせめぎ合いです。正規分布を仮定でき、別資料に「約95%が1〜3 kg」とあれば、中心から両端までの距離がおよそ標準偏差2個分なので0.5 kgが目安になります。上下限しか分からなければ、どの値が多いかまで決めつける必要はありません。

##### 例B　種類の出荷比率を入れると、同じ試験結果から選ぶ答えが変わる

**問題設定**　手元の装置はA型かB型です。ある試験に成功する確率は、A型なら25%、B型なら75%です。実際に一回試したところ成功しました。装置の種類を一つ答え、さらにA型である確率も知りたいとします。工場の出荷比率はA型80%、B型20%で、装置は出荷品から無作為に一台選ばれました。

**設計とソルバーの計算**　A型をID 0、B型をID 1とします。`prior` は装置を選んだ時点での種類の確率、`predict` は種類が決まったときの成功確率を扱います。`loss` は実際に成功したという記録を採点します。

| 候補 | 出荷比率 | 成功確率 | 成功した個体が全出荷品に占める割合 |
|---|---:|---:|---:|
| A | 0.80 | 0.25 | 0.20 |
| B | 0.20 | 0.75 | 0.15 |

ソルバーは点数を足し、小さい方を優先します。確率を掛けたときに大きい方を優先できるよう、確率 $p$ を $-\log p$ に変換して渡します。 $-\log(pq)=-\log p-\log q$ なので、出荷比率と成功確率を別の関数で採点しても、両方を掛けた結果と同じ優先順位になります。

**実行例**　`c03b_v17.cpp`

```cpp
// 成功を一度観測した装置の種類を推定し、事前情報の有無を比べる。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;
    S::Parameters p;
    const auto type = p.category(0, 2);  // A=0、B=1
    auto predict = [type](int, const McmcState& s) {
        return s.discrete[type] == 0 ? 0.25 : 0.75;  // 試験の成功確率
    };
    auto loss = [](const McmcState&, const Row& r, double success) {
        return S::bernoulli_loss(r.value, success);
    };
    auto prior = [type](const McmcState& s) {
        return S::bernoulli_loss(s.discrete[type], 0.20);  // Bの出荷比率
    };
    std::vector<Row> rows{{0, 1}};  // 試験番号0、結果1は成功
    auto plain = S::make_numeric_session(p, S::make_observation_model(rows, predict, loss));
    auto fit = S::make_numeric_session(p, S::make_observation_model(rows, predict, loss, prior));
    const auto x = plain.solve(S::Budget::for_steps(200));
    const auto y = fit.solve(S::Budget::for_steps(200));
    if (!x.state || !y.state) return 1;
    std::cout << x.state->discrete[type] << ' ' << y.state->discrete[type] << '\n';

    // Aだった標本の割合を、観測後にAである確率の近似値にする。
    auto r = fit.sample(S::Budget::for_steps(60000), [type](const McmcState& s) {
        return s.discrete[type] == 0 ? 1.0 : 0.0;
    });
    if (!r.summary.mean()) return 1;
    std::cout << *r.summary.mean() << '\n';
}
```

**出力例**

```text
1 0
0.571393
```

**出力を読む**　1行目の `1 0` は、事前項なしではB、出荷比率を入れるとAを選んだという意味です。総点はAが $-\log 0.20\approx1.609$、Bが $-\log 0.15\approx1.897$ です。2行目は、`sample` が状態を繰り返し記録し、そのうちAだった割合を求めたものです。記録一件を標本と呼びます。Aなら1、Bなら0を返すと、それらの平均がAの割合になります。手計算では $0.20/(0.20+0.15)=4/7$ で、約0.571です。最良候補がAでも、Bの可能性は約43%残ります。

**同じ関数に二つの確率を渡す理由**　`bernoulli_loss(value, p)` は、値が1になる確率を `p` とし、値が1なら $-\log p$、0なら $-\log(1-p)$ を返します。`prior` の中では「B型か」を採点するので、確率には出荷比率0.20を渡します。`loss` の中では「試験が成功したか」を採点するので、確率には候補ごとの成功率0.25か0.75を渡します。この二つを入れ替えると別の問題を解くことになります。

**注意**　種類が三つ以上ならIDごとの確率を用意し、該当する確率の負の対数を返します。確率0は正の無限大で表せます。少数の候補を全て試せる問題では、この表のように厳密に計算する方法も使えます。

##### 例C　二つの値がどう違うかを知っている場合

**問題設定**　基準機と予備機の設定値は0〜20の整数です。基準機の値を $a$、予備機を $b$ とします。経験上、基準機は10付近で幅2、予備機は基準機より1だけ高く、差の幅は0.5です。今回測れたのは基準機だけで、測定値12、測定誤差の標準偏差0.5でした。予備機の値も推定できるでしょうか。

**設計とソルバーの計算**　直接測っていない予備機の値をどのように動かしても、基準機の観測だけから計算した損失は変わりません。一方、`prior` は一組の状態を受け取るので、 $a$ 自体と差 $b-a$ の両方を採点できます。整数の候補に、以下の二つの二乗の罰点を使います。

**実行例**　`c03c_v17.cpp`

```cpp
// 別々の機械の設定値を、基準と二台の差に関する知識から推定する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;
    S::Parameters p;
    const auto a = p.integer(5, 0, 20);
    const auto b = p.integer(5, 0, 20);
    auto predict = [a, b](int machine, const McmcState& s) {
        return static_cast<double>(s.discrete[machine == 0 ? a : b]);
    };
    auto prior = [a, b](const McmcState& s) {
        const double x = static_cast<double>(s.discrete[a]);
        const double y = static_cast<double>(s.discrete[b]);
        return S::gaussian_loss(x, 10.0, 2.0)       // 基準機の設定
             + S::gaussian_loss(y - x, 1.0, 0.5);  // 2台目と基準機の差
    };

    std::vector<Row> rows{{0, 12, 0.5}};  // 基準機だけ観測
    auto model = S::make_observation_model(std::move(rows), predict, S::Gaussian{}, prior);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(15000));
    if (!r.state) return 1;
    std::cout << r.state->discrete[a] << ' ' << r.state->discrete[b] << '\n';
}
```

**出力例**

```text
12 13
```

**出力を読む**　基準機12、予備機13が得られます。基準機を12に固定すると、予備機が13の候補は差がちょうど1です。予備機が11なら差は−1で、想定していた差から2、すなわち標準偏差の4倍だけ外れます。点差は $4^2/2=8$ です。どちらも基準機の測定損失は0で、この差は `prior` だけから生まれます。

**自分の問題で確認すること**

- 別々に得た独立な事前情報なら、それぞれの負の対数を足せます。関係がある場合は、差や比、片方を与えたときのもう片方の分布など、実際に知っている関係を書きます。例Cは有限個の整数の組に対して、二つの項の和で優先度を定めています。
- 今回の観測から推定した値を強い事前情報として入れ、同じ観測を全てもう一度足すと、情報を二重に数えます。例えば事前項なし、想定した幅、幅を2倍にした場合の三通りで、別のデータに対する予測を比べてください。
- 事前項の幅、`row.scale` に入れる測定誤差、`p.real` の第4引数に入れる提案の移動幅は別の量です。前二つは評価を変え、最後の一つは候補の作り方を変えます。
- 正の量 $\sigma$ を $u=\log\sigma$ で表して標本を採る場合、元の尺度上の密度を $u$ 上に移すと変換係数 $\exp(u)$ が掛かります。元の密度の負の対数に $-u$ を加えます。初めから $u$ 上で定めた密度や、元の関数の最小値だけを探す場合に、この補正を機械的に加えないでください。
- 全ての開始状態が禁止されると、ソルバーは移動を始められず `NoFiniteState` で止まります。少なくとも一つは有限の総点を持つ開始状態を用意します。実数の合計を厳密に固定するような制約なら、最後の一変数を他の変数から計算する方法もあります。

#### C04. loss.mean　採点用の値を、答えとして読みたい単位へ直す

**目的**　ソルバーに渡す予測値が、そのまま人に提示したい値とは限りません。`mean` は、損失に入力する予測値を、ある状態のもとでの観測値の平均に変換します。成功か失敗かを1と0で記録する問題では、この平均が成功確率です。

**例題**　同じ条件で対戦を4回行い、3勝1敗でした。次の試合の勝率を知りたいとします。ここでは、未知の勝率 $p$ をそのまま動かす代わりに、勝つ確率と負ける確率の比の自然対数 $t=\log(p/(1-p))$ を動かします。この数をロジットと呼びます。勝率75%なら勝ちと負けの比は3対1で、ロジットは $\log 3\approx1.099$ です。

**ソルバー内部の流れ（疑似コード）**

`TrialLoss` は `operator()` と `mean` を持つ型です。`loss(...)` と書くと前者、`loss.mean(...)` と書くと後者が動きます。`solve` が使うのは一番上の経路です。

```cpp
// 疑似コード　add_terms、prediction、mean_prediction を比較する
// 観測した試合を採点するとき。予測はロジットのまま使う。
double score_row(const Row& row, const State& s) {
    const double t = predict(row.input, s);
    return loss(s, row, t);
}

// 利用者が生の予測を求めたとき。
double prediction(int game, const State& s) {
    return predict(game, s);
}

// 利用者が勝率を求めたときだけ、損失型の mean に渡す。
double mean_prediction(int game, const State& s) {
    return loss.mean(prediction(game, s));
}
```

5試合目について `prediction(5, state)` を呼ぶと約1.099が返ります。ロジットは1を超えても正常です。`mean_prediction(5, state)` を呼ぶと、予測をもう一度計算し、`mean` で $1/(1+\exp(-t))$ に変換した約0.75が返ります。この読み出しで候補や総点は変わりません。

**実装**　`calls` は自分で書いた `mean` の実行回数です。二つの処理を別々に確かめるため、標準の `BernoulliLogit` を利用した損失型を定義します。

**実行例**　`c04_v17.cpp`

```cpp
// 得点の計算に使う値と、人が読みたい成功確率を分ける。
#include "mcmc_estimator_v17.hpp"
using S = McmcEstimator<>;
using Row = S::Observation<int>;

struct TrialLoss {
    int& calls;
    double operator()(const McmcState& s, const Row& r, double logit) const {
        return S::BernoulliLogit{}(s, r, logit);
    }
    double mean(double logit) const {
        ++calls;
        return S::BernoulliLogit::mean(logit);
    }
};

int main() {
    S::Parameters p;
    const auto t = p.real(0, -6, 6);
    auto predict = [t](int, const McmcState& s) { return s.real[t]; };
    std::vector<Row> rows{{1, 1}, {2, 1}, {3, 1}, {4, 0}};  // 3勝1敗
    int calls = 0;
    auto model = S::make_observation_model(std::move(rows), predict, TrialLoss{calls});
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(10000));
    if (!r.state) return 1;

    const double raw = fit.model().prediction(5, *r.state);
    std::cout << calls << ' ' << raw << '\n';
    const double probability = fit.model().mean_prediction(5, *r.state);
    std::cout << calls << ' ' << probability << '\n';
}
```

**出力例**

```text
0 1.09862
1 0.750001
```

**出力を読む**　左の列は呼び出し回数です。探索と生の予測の取得を終えても0回、勝率を取得して初めて1回になります。右の列は約1.099から約0.75に変わり、手計算の3勝÷4試合に合います。

**設計のコツと注意点**　標準の成否モデルだけで済む問題なら `S::BernoulliLogit{}` をそのまま渡せます。独自損失の `mean` に渡るのは予測の戻り値一つです。変換に補助情報も必要なら、予測側でそれを含む構造体を返すか、利用者側で変換します。通常の損失ラムダには `mean` がないため、`mean_prediction` は使えません。複数の仮説で平均したいときは、それぞれの状態で確率に変換してから集計します。

### 8.2　複数の測定で使う表と、その訂正を扱う

#### C05. Context 付きの predict と prior　全ての測定に同じ既知情報を渡す

**目的**　各観測行に大きな表を複製したくないとき、その表をモデルに一つ持たせられます。このようにモデルが所有して各関数に渡す既知のデータを `Context` と呼びます。

**例題**　配送車の走行記録から、1 km走るのに平均何分かかるかを1〜8の整数で推定し、未走行の経路の時間を予測します。経路ごとの距離は既知です。別の記録では、この車種の所要時間は通常1 kmあたり2分、標準偏差1分です。

| 経路番号 | 地図上の距離 | 実測時間 | どう使うか |
|---|---:|---:|---|
| 0 | 2 km | 6分 | 推定に使う |
| 1 | 4 km | 12分 | 推定に使う |
| 2 | 5 km | 未測定 | 推定後に予測する |

**設計**　経路番号と実測時間の組が観測行です。全経路の距離と別資料の中心値は既知なので `Map` にまとめます。ソルバーが動かすのは、全経路に共通する「1 kmあたり何分か」という一つの数です。

**ソルバー内部の流れ（疑似コード）**

`make_context_model` に渡した地図を観測モデルが保持します。一つの候補 `state` を採点する間、地図と候補は共通で、経路番号が行ごとに変わります。この例では全ての観測の重みは1です。標準の正規損失を計算する部分を `loss` と書きます。

```cpp
// 疑似コード　add_terms から共通の地図を渡す
const auto& map = model.context();         // モデルが保持している同じ地図
double sum = prior(map, state);           // 地図は先頭の引数に渡る

for (const auto& row : rows) {
    int route = row.input;                // 経路0、次に経路1
    double y = predict(map, route, state);
    sum += loss(state, row, y);           // loss の引数には地図を足さない
}
```

1 kmあたり3分の候補では、別資料の中心2との差が1なので、`prior` は0.5を返します。`predict` は経路0で6分、経路1で12分を返し、どちらも実測と一致するので総点は0.5のままです。

一方、1 kmあたり2分の候補では事前項は0ですが、予測時間は4分と8分です。実測との差の二乗の半分を足すと総点は10です。`solve` は3分の方を良い候補として記録します。推定後に `prediction(2, state)` を呼ぶと、未測定の経路2にも同じ地図を使えます。

**実行例**　`c05_v17.cpp`

```cpp
// 経路番号だけを観測に記録し、全経路の距離表をモデルが一つ持つ。
#include "mcmc_estimator_v17.hpp"

struct Map {
    std::array<double, 3> km;
    double usual_minutes_per_km;
};

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;
    S::Parameters p;
    const auto rate = p.integer(1, 1, 8);  // 1 km当たりの所要分数
    Map map{{2, 4, 5}, 2};
    auto predict = [rate](const Map& m, int route, const McmcState& s) {
        return m.km[route] * static_cast<double>(s.discrete[rate]);
    };
    auto prior = [rate](const Map& m, const McmcState& s) {
        const double a = static_cast<double>(s.discrete[rate]);
        return S::gaussian_loss(a, m.usual_minutes_per_km, 1.0);
    };
    std::vector<Row> rows{{0, 6}, {1, 12}};  // 経路番号と実測分数
    auto model = S::make_context_model(std::move(rows), map, predict, S::Gaussian{}, prior);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(2000));
    if (!r.state) return 1;
    std::cout << r.state->discrete[rate] << ' ' << r.energy << ' '
              << fit.model().prediction(2, *r.state) << '\n';
}
```

**出力例**

```text
3 0.5 15
```

**出力を読む**　順に、1 kmあたり3分、総点0.5、経路2の予測15分です。別の車種に替えるなら、まず参照する距離表と、その車種について知っている中心値を決めます。

**注意**　`Context` が先頭に追加されるのは `predict` と `prior` です。自分で行損失を実装しても、引数は `loss(state, row, predicted)` の3個です。損失でも距離が必要なら、予測時間と距離をまとめて返す方法があります。構築後に手元の `map` を書き換えても、モデル内にコピーされた表には反映されません。表そのものの誤記を直すには `fit.update_model` を使います。日によって距離が変わる道なら、過去の測定がどの時点の距離を使うか分かるよう、日付や地図の版も行に残します。

#### C06. edit　誤っていた既知情報を直し、同じ観測から推定し直す

**目的**　保持中のデータの意味を変えたら、以前に計算した候補の点数も変わります。`update_model` に渡す `edit` は、ソルバーが実際に使うモデルを編集し、古い点数を使った探索が続かないようにするための関数です。

**例題**　ある経路を走ったら12分かかりました。距離を3 kmと登録していたので、1 kmあたり4分と推定していました。後日、登録ミスが見つかり、測定当時から実際には4 kmだったと判明しました。実測時間は12分のままです。新しい答えは1 kmあたり3分になるはずです。

**ソルバー内部の流れ（疑似コード）**

編集時にすぐ行う処理と、次に `solve` を呼ぶまで保留する処理を分けて追います。ここでは編集前に最良候補を一つ得ています。

```cpp
// 疑似コード　update_model の直後と、次の synchronize の冒頭
// update_model(edit) の中。変更するのはセッションが持つモデル。
edit(model);                       // 経路0の距離を3 kmから4 kmに訂正
priority = best;                   // 前の答えは再評価用にとっておく
best.reset();                      // 新しい条件での最良候補はまだない
best_energy = INFINITY;
++revision;
warmup_left = warmup_target;

// 次の solve の開始時。まず以前の最良候補を新しい条件で採点する。
double score = evaluate(*priority);
update_best(*priority, score);
// 続いて必要な開始状態を再評価し、そこから探索を進める。
```

`edit` はモデルを変更可能な参照で一度受け取ります。ソルバーは `edit` の戻り値を使いません。`priority` は以前の最良候補、`warmup_target` は標本を採る前の準備回数、`warmup_left` は残っている準備回数です。内部の `changed` と `invalidate` が、古い点数に加えて未完了の試行や未出力の標本も無効にします。`revision` は評価条件を識別する番号です。

| いつ読むか | 距離と予測時間 | その時点での結果 |
|---|---|---|
| 編集前 | 3 kmを1 kmあたり4分で走ると12分 | `solve` が返した `before.state` の中の所要分数は4 |
| 編集直後 | 距離は4 km。まだ採点していない | 手元の `before.state` の所要分数は4のまま。`fit.best().state` は空 |
| 次の `solve` が前の答えを採点した時点 | 4 kmを1 kmあたり4分で走ると16分 | 実測12分から4分ずれるので損失は8 |
| 探索で1 kmあたり3分を試した時点 | 4 kmを1 kmあたり3分で走ると12分 | 損失が0になり、最良候補を更新 |

**実行例**　`c06_v17.cpp`

```cpp
// 登録距離の誤りを訂正する。測定時間の記録自体は変えない。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;
    S::Parameters p;
    const auto rate = p.integer(1, 1, 8);
    auto predict = [rate](const std::vector<double>& km, int route, const McmcState& s) {
        return km[route] * static_cast<double>(s.discrete[rate]);
    };
    std::vector<Row> rows{{0, 12}};  // 経路0を通ると12分かかった
    std::vector<double> distances{3.0};  // 登録上は3 km
    auto model = S::make_context_model(std::move(rows), distances, predict);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto before = fit.solve(S::Budget::for_steps(2000));
    if (!before.state) return 1;

    auto edit = [](auto& owned) {
        owned.context()[0] = 4.0;  // 正しい距離は4 km
    };
    fit.update_model(edit);
    std::cout << before.state->discrete[rate] << ' '
              << (fit.revision() != before.revision) << ' '
              << (fit.best().state != nullptr) << '\n';

    const auto after = fit.solve(S::Budget::for_steps(2000));
    if (!after.state) return 1;
    std::cout << after.state->discrete[rate] << '\n';
}
```

**出力例**

```text
4 1 0
3
```

**出力を読む**　1行目の `4 1 0` は「前の答えが4」「条件の番号が変わった」「現時点の最良候補はまだない」を意味します。2行目の3が、更新後の推定値です。編集時には探索を行わず、次に実行したときの予算で計算します。

**設計のコツと注意点**　`auto& owned` の `&` は重要です。値渡しではコピーだけを編集して終わります。今回のような誤記なら過去にも訂正を適用できます。今日から別の道が開通した場合は、過去の距離を変えないよう観測時の距離か地図の版を行ごとに持ちます。測定が一件増えただけなら `add_observations`、記録そのものを入れ替えるなら `replace_observations` を使えます。評価条件を変えた前後の標本は分けて集計します。

### 8.3　一つに絞れない候補から、提出する答えを作る

#### C07. project　それぞれの仮説で予測してから平均する

**目的**　`sample` は、未知の状態を確率的に動かしながら、その時点の状態を繰り返し記録します。一回の記録を「標本」と呼びます。`project` に書くのは、一つの標本から、最後に平均したい数値を作る計算です。

**例題**　A型とB型の装置が同数あり、どちらか一台が無作為に選ばれました。A型なら毎回25%、B型なら毎回75%の確率で試験に成功します。装置が決まれば試験の成否は互いに独立です。1回目に成功しました。**同じ装置を使って、2回目も成功する確率**を求めます。

1回目に成功した装置のうち、A型とB型の比は $0.5\cdot0.25$ と $0.5\cdot0.75$ の比、すなわち1対3です。最もありそうなB型だけで予測すると75%ですが、A型の可能性がまだ25%あります。両方を考慮した次の成功確率は次の通りです。

$$0.25\cdot0.25+0.75\cdot0.75=0.625$$

**ソルバー内部の流れ（疑似コード）**

`fit.sample(budget, project)` は、標本を一件受け取るたびに何をするかを決め、その処理を `sample_each` に渡します。`emit` はここでソルバーが用意する受け取り用の関数です。

```cpp
// 疑似コード　sample が sample_each に集計処理を渡す
// sample を呼ぶたびに今回分の集計を空にする。
Moments<double> summary;
auto emit = [&](const State& current, double energy, int chain) {
    const double value = project(current);  // この装置なら次も成功する確率
    summary.add(value);                     // 件数、平均、分散用の値を更新
};

auto report = sample_each(budget, emit);    // 記録する時点ごとに emit が動く
return SampleResult{summary, report, revision(), warmup_left};
```

準備中は `emit` が呼ばれないため、`project` も動きません。採取中は、候補に移ったかどうかを決めた後で、記録する時点の状態が `current` に入ります。移動を棄却した回は、元の機種から予測します。

例えば記録がB、B、A、Bなら、`summary.add` が受け取る値は0.75、0.75、0.25、0.75で、平均は0.625です。`project` の戻り値は集計にだけ使われます。何を平均するかを変えても、候補の作り方や採否の判定には影響しません。

**実行例**　`c07_v17.cpp`

```cpp
// 最も有望な機種だけに決めず、次の試験に成功する確率を求める。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;
    S::Parameters p;
    const auto type = p.category(0, 2);  // AとBは初めは同じ確率
    auto predict = [type](int, const McmcState& s) {
        return s.discrete[type] == 0 ? 0.25 : 0.75;
    };
    auto loss = [](const McmcState&, const Row& row, double success) {
        return S::bernoulli_loss(row.value, success);
    };
    std::vector<Row> rows{{1, 1}};  // 1回目は成功
    auto model = S::make_observation_model(std::move(rows), predict, loss);
    auto fit = S::make_numeric_session(p, std::move(model));

    auto project = [&](const McmcState& s) {
        return fit.model().prediction(2, s);  // 仮にこの機種なら2回目は何割成功するか
    };
    const auto r = fit.sample(S::Budget::for_steps(60512), project);
    if (!r.summary.mean()) return 1;
    std::cout << r.summary.count() << ' ' << *r.summary.mean() << '\n';
}
```

**出力例**

```text
60000 0.625192
```

**出力を読む**　この設定では、60,512回のうち最初の512回が準備、残り60,000回が採取です。平均は手計算の0.625付近になります。`project` を「Bなら1.0、Aなら0.0」に替えれば、今度はB型である確率約0.75が得られます。答えたい質問を変えると、同じモデルでも集計する値が変わります。

**注意**　戻り値は有限な `double`、`std::array<double, N>`、`std::vector<double>` から選び、成分の数と順番は一定にします。標本が0件なら `mean()`、2件未満なら `variance()` は空です。この例での分散は、型の違いによる成功確率のばらつきです。次の試験で実際に出る0と1のばらつきは含みません。出現頻度には既に仮説のもっともらしさが反映されています。集計時に同じ確率を重ねて掛けないようにします。

#### C08. emit　採否を決めた後の状態を一件ずつ受け取る

**目的**　どの探索系列からどんな標本が出たかを記録したいとき、`sample_each` に `emit` を渡します。一つの開始状態から「候補を作る、採用するか決める」を繰り返す系列を**鎖**と呼びます。複数の鎖を使うと、開始点によって結果が違っていないかを別々に調べられます。

**例題**　品物は棚0か棚1にあり、確実な検査で棚0にはないと判明しています。正しい答えは棚1だけです。ここでは動作を確認するため、二つの鎖を両方とも棚1から始め、毎回反対の棚へ移る提案をします。提案が一度も採用されなかったとき、標本数は0になるでしょうか。

**ソルバー内部の流れ（疑似コード）**

`run` が一回の試行を終える部分です。`chain` は今回動かす鎖の番号です。`since_last` は前回の記録から何回試したかを、鎖ごとに数えます。ここでは記録をすぐ渡せるだけの時間が残っています。

```cpp
// 疑似コード　run で採否決定後に出力間隔を数える
if (accepted) {
    states[chain] = next;
    energies[chain] = score;
}
++report.steps;                              // 棄却しても1回

if (phase == Phase::Sample) {                // 準備中は数えない
    ++since_last[chain];                     // 採用されたかには関係しない
    if (since_last[chain] == sample_stride) {
        since_last[chain] = 0;
        emit(states[chain], energies[chain], chain);
        ++report.emitted;
    }
}
```

この例では、提案された棚0の総点が正の無限大なので `accepted` は毎回 `false` です。先頭の更新を飛ばすため、`states[chain]` は棚1のままです。`emit` が最初の `if` の外にあることがポイントです。

| 全体で何回目か | 各鎖で起きること | `emit` に渡る値 |
|---|---|---|
| 1〜4回目 | 準備に使う | なし |
| 5、6回目 | 各鎖の採取1回目 | なし |
| 7、8回目 | 各鎖の採取2回目。間隔2に到達 | `(1, 0.0, 0)`、`(1, 0.0, 1)` |
| 9、10回目 | 各鎖の採取3回目 | なし |
| 11、12回目 | 各鎖の採取4回目。再び間隔2に到達 | `(1, 0.0, 0)`、`(1, 0.0, 1)` |

引数は順に、現在の棚番号、その棚の総点、0始まりの鎖番号です。利用者の `emit` が配列に回数を加えます。ソルバーはその戻り値を使いません。

**実行例**　`c08_v17.cpp`

```cpp
// 採用された回数と、記録された標本数がどう違うかを確かめる。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<int>;
    // 0と1のうち、検査によって0はあり得ないと判明している。
    auto model = [](int x) {
        return x == 1 ? 0.0 : std::numeric_limits<double>::infinity();
    };
    auto flip = [](int current, int& next, S::Rng&, const S::MoveContext&) {
        next = 1 - current;
        return true;  // 候補を採点する
    };
    S::Param settings;
    settings.warmup_steps = 4;
    settings.sample_stride = 2;
    auto fit = S::make_session({1, 1}, model, S::symmetric_move(flip), settings);

    std::array<int, 2> total{}, ones{};
    auto emit = [&](int x, double energy, int chain) {
        assert(energy == 0.0);
        ++total[chain];
        if (x == 1) ++ones[chain];
    };
    const auto r = fit.sample_each(S::Budget::for_steps(12), emit);
    std::cout << r.steps << ' ' << r.accepted << ' ' << r.emitted << '\n';
    for (int i = 0; i < 2; ++i) std::cout << total[i] << ' ' << ones[i] << '\n';
}
```

**出力例**

```text
12 0 4
2 2
2 2
```

**出力を読む**　1行目は試行12回、受理0回、出力4件です。続く2行は各鎖の「標本数、棚1だった数」で、両方とも2件中2件です。同じ場所にとどまった時間も、その仮説が出現する割合の一部です。

**設計のコツと注意点**　今回は動作が手で追えるように答えの決まった例を使いました。実際には標本の一成分を保存して中央値を取ったり、各行動の費用を累計したりできます。引数の状態へのポインタを保持せず、必要な値をコピーします。期限のために出力を一件保留した場合、同じ採取段階を再開した直後に、再開時に渡した `emit` へ届くことがあります。分割して続けるときは集計先を保ち、`revision()` や予測条件が変わったら別の集計を始めます。異なる開始位置から始めた鎖で答えが食い違うときは、どちらかの鎖が一部の候補しか訪れていない可能性があります。鎖別の結果と、提案で動ける範囲を調べてください。

### 8.4　自分で総点を計算する場合と、差分を使う場合

似た引数を取る関数でも、ソルバーが戻り値に対して行う計算が違います。実装前に「どちらが変わったか」を確認します。

| 状況 | 書く関数 | その関数が返す値 | ソルバーが行うこと |
|---|---|---|---|
| 仮説を一つ採点する | `model(state)` | その仮説の総点 | 受け取った値を総点とする |
| 採点基準は同じで、仮説を替えた | `candidate(cur, next, now)` | 次の仮説の総点 | 受け取った値を現在の総点と比較する |
| 仮説は同じで、採点基準を変更した | `delta(state)` | 変更後の総点から変更前の総点を引いた値 | 受け取った値を保存済みの総点に足す |

#### C09. model または evaluate　観測の順序も含め、一組の候補を丸ごと採点する

**目的**　観測を一件ずつ独立に採点しにくい問題では、自分で全記録を読み、候補一組の総点を返せます。モデルは関数でも、関数のように呼び出せる構造体でも構いません。構造体で `model(state)` という書き方を可能にするのが `operator()` です。

**例題**　一定の量を計器で二度測ると、順に2、1と表示されました。知りたい真の量は0〜3の整数です。この計器には、直前の測定誤差の半分が次の測定にも残る癖があります。例えば正しい値が0で、最初に2と出たなら、次に1と出るのは自然です。二回目の1を全て新しい誤差とみなすと、この候補を必要以上に不利にします。

**設計**　実測から候補の値を引いたものを「残差」とします。最初の測定には持ち越しがありません。二回目からは、残差のうち前回の半分で説明できない部分だけを採点します。新たな誤差の標準偏差は1です。さらに、別の情報として真の量は0付近に多いとし、候補の値の二乗の半分を一度だけ加えます。

| 仮の真値 | 候補自体への点数 | 1回目の新しい誤差と点数 | 2回目の新しい誤差と点数 | 総点 |
|---|---:|---|---|---:|
| 0 | 0 | 誤差2、点数2 | $1-0.5\cdot2=0$ で0 | 2 |
| 1 | 0.5 | 誤差1、点数0.5 | $0-0.5\cdot1=-0.5$ で0.125 | 1.125 |

**ソルバー内部の流れ（疑似コード）**

`make_numeric_session(p, model)` で、測定列を持つ `Series` を登録します。ソルバーが自作の全体評価を使うときの `evaluate_some` を、一候補に絞って書くと次のようになります。

```cpp
// 疑似コード　evaluate_some で自作の全体評価を呼ぶ
double evaluate_one(const State& state) {
    double score = model(state);    // Series::operator() が全時刻を処理
    ++report.terms;                 // 読んだ行数にかかわらず1項
    ++report.evaluations;           // 一組の評価が完了
    return score;
}

// 開始時と、その後に有効な候補を一つ試したとき。
double now = evaluate_one(initial); // 真値0なら2
double score = evaluate_one(next);  // 真値1なら1.125
```

ここでは `model(state)` が返した数をそのまま総点とし、`now` と `score` を比べて移動を判定します。ライブラリ側には測定列を読むループがありません。そのため、事前項を足すこと、行ごとに重みを掛けること、計器の誤差を最初に0に戻して時刻順に処理することは、全て自分の関数の担当です。

**実行例**　`c09_v17.cpp`

```cpp
// 一つ前の測定のずれが、次にも半分だけ残る計器を扱う。
#include "mcmc_estimator_v17.hpp"

struct Series {
    std::vector<double> readings;

    double operator()(const McmcState& s) const {
        const double level = static_cast<double>(s.discrete[0]);
        double energy = McmcEstimator<>::gaussian_loss(level, 0.0, 1.0);
        double previous = 0.0;  // 毎回ここから時系列を再生する
        for (double y : readings) {
            const double residual = y - level;
            energy += McmcEstimator<>::gaussian_loss(residual, 0.5 * previous, 1.0);
            previous = residual;
        }
        return energy;  // 一組の候補の総点
    }
};

int main() {
    using S = McmcEstimator<>;
    S::Parameters p;
    p.integer(0, 0, 3);
    Series model{{2, 1}};
    auto zero = p.initial(), one = zero;
    one.discrete[0] = 1;
    std::cout << model(zero) << ' ' << model(one) << ' ' << model(zero) << '\n';
    auto fit = S::make_numeric_session(p, model);
    const auto r = fit.solve(S::Budget::for_steps(1000));
    if (!r.state) return 1;
    std::cout << r.state->discrete[0] << ' ' << r.energy << '\n';
}
```

**出力例**

```text
2 1.125 2
1 1.125
```

**出力を読む**　1行目は真値を0、1、0と手動で替えた結果です。最初と最後が一致するので、直前に採点した別の候補の誤差が残っていません。2行目は探索で得た真値1とその総点1.125です。

**注意**　自作の全体評価では、一回の呼び出しが `report.terms` の1項です。関数の中で何万件の観測を読んでも、ソルバーはその途中で時間を確認できません。一行ずつ独立に計算でき、期限で中断したい場合は標準の観測モデルが向いています。時系列の並べ替えや、評価のたびに異なる乱数を使うことにも注意してください。

#### C10. candidate　動いた部分だけを計算して、次の候補の総点を返す

**目的**　候補を一部だけ変えるたび、無関係な箇所まで計算し直すと時間がかかります。現在の総点を利用し、変わった項だけを引き直せるなら、`candidate` で計算を省けます。

**例題**　二つのつまみの目盛りを $x,y$ とします。合わせたい値はそれぞれ2と5で、目標からのずれの二乗を半分にして足します。今回は左のつまみだけを0から1に動かします。右は3のままです。全計算と差分計算を手で比べられるよう、つまみを二つに絞っています。

| 状態 | 左の点数 | 右の点数 | 総点 |
|---|---:|---:|---:|
| 現在の $(0,3)$ | 2 | 2 | 4 |
| 試したい $(1,3)$ | 0.5 | 2 | 2.5 |

**ソルバー内部の流れ（疑似コード）**

開始時は比較元がないため、`Cost::operator()` で現在の総点 `now` を求めます。`run` が次の候補を採点するときには、モデルが `candidate` を持っていれば、そちらを選びます。`if constexpr` はコンパイル時に決まる分岐です。

```cpp
// 疑似コード　synchronize での初回評価と run での候補評価
// 開始時。ここで得た now は次の試行にも引き継ぐ。
auto cur = first;                            // (0, 3)
double now = model(cur);                     // 4

// 最初の提案で左のつまみだけ動き、有効な next = (1, 3) ができた。
double score;
if constexpr (requires { model.candidate(cur, next, now); }) {
    score = model.candidate(cur, next, now); // 2.5。ここで総点が確定する
} else {
    score = model(next);                     // 差分を用意しなければ全評価
}

// 今回の対称な提案では、温度 T と乱数の対数 log_u で判定する。
bool accepted = (log_u <= (now - score) / T);
if (accepted) {
    cur = next;
    now = score;                             // 総点を代入する
}
```

実行例の `step` は、現在の $(0,3)$ をコピーした `next` を $(1,3)$ に変えます。`candidate` は古い左の点数2を引き、新しい0.5を加えます。**返す値は $4-2+0.5=2.5$ です。** 差の−1.5を返すと、ソルバーには「新しい総点が−1.5」と伝わってしまいます。

今回は両方向の提案確率が等しく、点数が改善したので採用されます。もし棄却なら末尾の代入は行われず、現在のつまみは $(0,3)$、総点は4のままです。

**実行例**　`c10_v17.cpp`

```cpp
// 二つのつまみのうち、変わった分だけを引き直して総点を返す。
#include "mcmc_estimator_v17.hpp"
struct Knobs { int x, y; };
using S = McmcEstimator<Knobs>;

struct Cost {
    double operator()(const Knobs& s) const {
        return S::gaussian_loss(s.x, 2.0) + S::gaussian_loss(s.y, 5.0);
    }
    double candidate(const Knobs& cur, const Knobs& next, double now) const {
        if (cur.y != next.y) return (*this)(next);  // 対応していない変更は全計算
        return now - S::gaussian_loss(cur.x, 2.0)
                   + S::gaussian_loss(next.x, 2.0);
    }
};

int main() {
    Cost cost;
    const Knobs first{0, 3};
    auto step = [](const Knobs& cur, Knobs& next, S::Rng&, const S::MoveContext&) {
        next.x = 1 - cur.x;  // ここでは0と1の切り替えを1回だけ試す
        return true;
    };
    auto fit = S::make_session({first}, cost, S::symmetric_move(step));
    const auto r = fit.solve(S::Budget::for_steps(1));
    if (!r.state) return 1;
    std::cout << cost(first) << ' ' << r.energy << ' ' << cost(*r.state)
              << ' ' << r.report.accepted << '\n';
}
```

**出力例**

```text
4 2.5 2.5 1
```

**出力を読む**　順に、開始点の全評価4、ソルバーが記録した総点2.5、選ばれた状態をもう一度全評価した値2.5、受理された回数1です。中央の二つが一致することが差分実装の検算になります。

**設計のコツと注意点**

- 先に正しい全評価を実装します。差分で安全に扱えない変更が起きたら、コード中の `(*this)(next)` のように全評価へ戻せます。
- `candidate` が呼ばれる段階では採否が決まっていません。採用済みの状態に対応する共有データを書き換えると、棄却した後の計算が壊れます。
- 実問題では、変えた成分に依存する全項を調べます。例えば目標値とのずれ以外に「二つのつまみの差」に罰点があれば、その罰点も引き直します。禁止条件や事前項も同様です。差分の利点は、一回の変更が全体の一部にしか影響しないときに大きくなります。

#### C11. delta　同じ候補について、新しく増えた点数だけを返す

**目的**　独自の全体評価を使っていて、後から測定が増えたときに、保持中の候補の点数を追加分だけで更新します。ここでは、モデルと実行予算を自分で管理する下位APIの `append_energy` を使います。標準の観測モデルをセッションで使っている場合は、通常 `add_observations` だけで済みます。

**例題**　物の長さを測り、初回は1 cm、次は5 cmでした。測定誤差の標準偏差は1 cmです。今の仮説は「本当の長さは3 cm」です。仮説を動かさず、二回目の測定が加わったときに、その仮説の点数だけを更新します。

- 初回の点数は $(1-3)^2/2=2$ です。ソルバーは既に2を持っています。
- 追加される点数は $(5-3)^2/2=2$ です。これが `delta` の戻り値です。
- 新しい総点は $2+2=4$ です。もし `delta` が4を返すと、ソルバーは保存していた2を足して6にしてしまいます。

**ソルバー内部の流れ（疑似コード）**

`engine.reset` が最初の候補を全評価し、総点2を保存します。`append_energy` を使うには、保持候補の採点が済み、有限の候補があることが必要です。`report.synchronized` と `report.has_estimate` の両方を確認します。

利用者が `readings` に5を追加してから `engine.append_energy(delta, budget)` を呼ぶと、ソルバーは内部で `synchronize` を実行します。以前の最良候補、各鎖の現在の候補の順に、次の処理を行います。

```cpp
// 疑似コード　append_energy から呼ぶ synchronize の増分処理
// 再評価が必要な候補を一組取り出したところ。
double old_energy = saved_energy;   // 本当の長さが3 cmという仮説の旧総点は2
double extra = delta(state);        // 新しい測定5 cmによる増分は2
double score = old_energy + extra;  // 足し算はソルバー側で行う

if (belongs_to_chain) {
    energies[chain] = score;        // その鎖が次に使う点数を更新
}
update_best(state, score);          // 新しい条件での最良候補を比較
```

以前の最良候補が、ある鎖の現在の候補として保持されている場合、その鎖の重複処理は省きます。どの候補についても、変えるのは点数です。新しい長さを提案する処理はありません。

**二つの差分の見分け方**　`candidate` は仮説を変えたときの `score = candidate(...)` です。`delta` は同じ仮説の採点条件を変えたときの `score = old_energy + delta(...)` です。右辺に既に何が含まれているかに注目してください。

**実行例**　`c11_v17.cpp`

```cpp
// 測定が一件増えたので、保持中の候補の点数を補正する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    S::Parameters p;
    p.real(3, 0, 6);
    std::vector<McmcState> initial{p.initial()};
    std::vector<double> readings{1.0};
    auto evaluate = [&](const McmcState& s) {
        double sum = 0.0;
        for (double y : readings) sum += S::gaussian_loss(y, s.real[0]);
        return sum;
    };
    S engine;
    auto budget = S::Budget::for_steps(1);
    const auto ready = engine.reset(initial, evaluate, budget);
    if (!ready.synchronized || !ready.has_estimate) return 1;
    std::cout << engine.best().energy << ' ';

    const double added = 5.0;
    readings.push_back(added);  // この先の全評価でも新しい測定を使う
    auto delta = [added](const McmcState& s) {
        return S::gaussian_loss(added, s.real[0]);  // 増えた一件だけ
    };
    budget = S::Budget::for_steps(1);
    const auto r = engine.append_energy(delta, budget);
    if (!r.synchronized || !r.has_estimate) return 1;
    std::cout << delta(initial[0]) << ' ' << engine.best().energy
              << ' ' << evaluate(initial[0]) << '\n';
}
```

**出力例**

```text
2 2 4 4
```

**出力を読む**　左から、旧総点2、追加分2、更新後の総点4、二件を最初から計算した総点4です。この例では比較のため、出力時に利用者側から `delta` と `evaluate` をもう一度直接呼んでいます。

**注意**　`delta` を渡しただけでは、以後の `evaluate` の中身は変わりません。今後の全評価にも追加分を含めます。予算が尽きた場合は、更新済みの全評価を渡して `run` を再開し、同じ増分を二度登録しません。一回の `delta` は途中で分割されません。増分が正しく求められない変更なら、`refresh` で全体を再評価します。

### 8.5　ソルバーが次に試す候補を作る

各変数に上下限があるだけなら、標準の数値提案から始められます。例えば、順列の中の一つの値だけを替えると、同じ値が二度現れてしまいます。そんなときは二つを交換する提案を自分で作ると、毎回正しい順列を試せます。合計を一定に保ちたい場合は、一方を増やした分だけ他方を減らす方法もあります。

| 候補の作り方 | 登録方法 | 自分の関数が返すもの |
|---|---|---|
| 行きと帰りの確率が等しい | `symmetric_move` | 採点するなら `true`、無効なら `false` |
| 行きと帰りの確率が違う | `hastings_move` | 逆向きの提案確率の対数から順向きの対数を引いた値 |
| 温度などを参照する独自の探索 | `make_session` に直接渡す | 対数提案比。有効で対称なら0、無効なら負の無限大 |

#### C12. symmetric_move　行きと帰りの確率が等しい候補を作る

**目的**　標準の数値変数の動かし方が問題に合わないとき、現在の状態をどのように変えるかを自分で決められます。逆向きにも同じ確率で提案できる操作なら、関数は「この候補を採点してよいか」を真偽値で返すだけで済みます。戻り値の型は `bool` とし、`S::symmetric_move(step)` で包んで登録します。

**例題**　横一列に0から4までの五つのマスがあり、一つに宝があります。手掛かりはなく、どのマスも同じ確率とします。仮の位置を一歩ずつ動かして記録したとき、左端のマス0が全記録の約1/5を占めるか調べます。正解が分かるこの小問で、端の処理の偏りを検出できます。

**ソルバー内部の流れ（疑似コード）**

`McmcEstimator<int>` の状態はマス番号一つです。`cur` は現在地、`rng` は乱数生成器、`ctx` は実行中の段階や温度の情報です。現在地0から、左右どちらかへ一歩動く試行を追います。

```cpp
// 疑似コード　symmetric_move が返す提案型と run の分岐
int next = cur;                          // 今いるマス0をコピー
bool valid = step(cur, next, rng, ctx);   // 利用者が next と有効性を決める
double ratio = valid ? 0.0 : -INFINITY;  // symmetric_move が数値に変換

const double log_u = rng.log_uniform();
bool accepted = false;
if (ratio != -INFINITY) {
    const double score = energy(next);   // 左に出たときは呼ばれない
    accepted = (log_u <= now - score);   // 採取中は温度1、対称なら補正0
    if (accepted) {
        cur = next;
        now = score;
    }
}
```

ここで `now` は現在の総点、`log_u` は0より大きく1以下の一様乱数の自然対数です。

- **左を引いた場合**　`next` は−1、`step` は `false` を返します。採点を飛ばすので `energy(-1)` は一度も呼ばれず、現在地は0のままです。
- **右を引いた場合**　`next` は1、`step` は `true` を返します。これは採点の許可です。今回は点数が同じで `log_u` が0以下なので採用されます。点数が悪化する問題では、ここから棄却されることもあります。

どちらの場合も、記録の時点で `cur` が0なら1.0、それ以外なら0.0を返すようにすると、その平均が左端にいた割合になります。

**実行例**　`c12_v17.cpp`

```cpp
// 位置0〜4を等確率で訪ねたい。端で外へ出る試行も1回に数える。
#include "mcmc_estimator_v17.hpp"
using S = McmcEstimator<int>;

bool step(const int& cur, int& next, S::Rng& rng, const S::MoveContext&) {
    next = cur + (rng.integer(2) == 0 ? -1 : 1);
    return 0 <= next && next <= 4;
}

int main() {
    auto energy = [](int x) {
        assert(0 <= x && x <= 4);  // 範囲外ではこの関数が呼ばれない
        return 0.0;
    };
    auto fit = S::make_session({0}, energy, S::symmetric_move(step));
    auto at_left = [](int x) { return x == 0 ? 1.0 : 0.0; };
    const auto r = fit.sample(S::Budget::for_steps(50512), at_left);
    if (!r.summary.mean()) return 1;
    std::cout << r.summary.count() << ' ' << *r.summary.mean() << '\n';
}
```

**出力例**

```text
50000 0.19244
```

**出力を読む**　50,000件の標本を取り、左端にいた割合を推定しています。この実行では約0.192で、手計算の0.2の近くです。隣にしか動かないため、続く標本同士には関連があります。

**最も間違えやすい点**　端で範囲外を引いたら、その回は元の位置にとどまります。範囲内の方向を引くまでやり直すと、0から1の提案確率は1、1から0は1/2となり、対称ではなくなります。また、二歩ずつの移動だけでは、0から始めると奇数に届きません。逆向き確率と、必要な全候補に到達できるかの両方を調べます。

#### C13. hastings_move　引きやすい候補ほど多く記録されてしまうのを防ぐ

**目的**　次に試す候補を偏った確率で引く場合があります。候補を引きやすいという理由だけで記録の割合が増えると、観測から知りたかった確率を読み違えます。`hastings_move` には、候補を作る処理と、その偏りを打ち消すための数を返す処理を書きます。

**例題**　隠されたスイッチの状態は0か1です。どちらも同じくらいありそうで、観測からも差は付かないとします。したがって、長く記録すれば1の割合は約50%になるはずです。しかし候補を作るくじは、現在地にかかわらず0を25%、1を75%の確率で引きます。補正せず毎回くじの結果に移ると、記録も75%に偏ります。

**ソルバーに伝える値**　今の状態を $s$、候補を $t$ とします。 $q(t\mid s)$ は「今が $s$ のときに $t$ を提案する確率」です。利用者が返すのは、逆向きと順向きの確率の比の自然対数です。

$$H=\log q(s\mid t)-\log q(t\mid s)$$

このくじは出発点に依存しません。逆向きは今の番号を引く確率、順向きは候補の番号を引く確率です。これがコードの `log(q(cur)) - log(q(next))` になります。

**ソルバー内部の流れ（疑似コード）**

`run` は `draw` に現在の状態 `cur`、候補を書き込む `next`、乱数生成器 `rng`、実行情報 `ctx` を渡します。`draw` は `next` を変更し、補正値 $H$ を返します。`hastings_move` はその値をソルバーに渡します。

```cpp
// 疑似コード　hastings_move が返す提案型と run の採否判定
int next = cur;
double h = draw(cur, next, rng, ctx);       // 候補と、逆向き・順向きの対数比
double log_u = rng.log_uniform();
if (h != -INFINITY) {
    double score = energy(next);
    double log_alpha = (now - score) / ctx.temperature + h;
    if (log_u <= log_alpha) {
        cur = next;
        now = score;
    }
}
```

`now` は現在の総点、`score` は次の候補の総点です。総点を $E$、悪化する動きをどれだけ許すかを決める温度を $T$、0より大きく1以下の一様乱数を $U$ とすると、`if` の条件は次の式に対応します。標本を採るときの温度は1です。

$$\log U\leq (E(s)-E(t))/T+H$$

この例は両方の総点が0です。0から1を提案した場合は `log_alpha` が $\log(1/3)$ なので、 $U$ が1/3以下のときだけ移ります。1から0への提案では $\log 3$ になるので必ず移ります。提案確率と採用確率の積を取ると、実際に移る確率は両方向で一致します。

| 向き | 提案される確率 | 戻す確率と進む確率の比 | 提案が採用される確率 | 実際に移る確率 |
|---|---:|---:|---:|---:|
| 0から1 | 3/4 | 1/3 | 1/3 | 1/4 |
| 1から0 | 1/4 | 3 | 1 | 1/4 |

**実行例**　`c13_v17.cpp`

```cpp
// 提案では1が3倍出る。採取後は0と1が半々になるように補正する。
#include "mcmc_estimator_v17.hpp"
using S = McmcEstimator<int>;

double draw(const int& cur, int& next, S::Rng& rng, const S::MoveContext&) {
    next = rng.integer(4) == 0 ? 0 : 1;
    auto q = [](int x) { return x == 0 ? 0.25 : 0.75; };
    return std::log(q(cur)) - std::log(q(next));  // 逆向きの対数 − 順向きの対数
}

int main() {
    auto energy = [](int) { return 0.0; };
    auto fit = S::make_session({0}, energy, S::hastings_move(draw));
    auto is_one = [](int x) { return static_cast<double>(x); };
    const auto r = fit.sample(S::Budget::for_steps(60512), is_one);
    if (!r.summary.mean()) return 1;
    std::cout << r.summary.count() << ' ' << *r.summary.mean() << '\n';
}
```

**出力例**

```text
60000 0.501783
```

**出力を読む**　60,000件の標本のうち、1が占める割合は約0.502です。0と1をそのまま平均すると、1の出現率になります。候補を作った回数と、採否を決めた後に記録された回数を区別すると、補正が効いたか検算できます。

**注意**　総点の差や温度を戻り値に足すとソルバー側の計算と重なります。同じ状態への提案や、候補を選び直す処理も含めて実際の提案確率を考えます。逆向きが起こり得なければ、負の無限大を返してその回を棄却します。NaNや正の無限大は渡せません。二候補だけなら直接列挙できるので、自作の提案を調べる小さなテストに向いています。

#### C14. propose　探索の進み具合で、次に試す候補の作り方を変える

**目的**　探索の初めは遠くまで試し、終わりに近づいたら細かく調整したいとき、候補を作る関数を直接渡せます。ソルバーが担当するのは現在の状態の保存、候補の採点、採否の決定です。自分で書くのは候補をどう作り、移動確率の偏りをどう伝えるかです。

**例題**　つまみを0〜4のいずれかに合わせます。目標は3で、評価値を「3からの差の二乗」とします。答えが3と分かっているこの小問で、遠くへ動ける期間と細かく調整する期間を使い分けます。`solve` が探索の進み具合に合わせて下げる数値を「温度」と呼びます。一般に、同じ程度に悪化する移動でも、温度が高い方が採用されやすくなります。

**登録と戻り値**　`make_session` の第3引数に提案関数を渡します。戻り値は逆向きの提案確率の自然対数から順向きの自然対数を引いた値です。ここでの左右移動は、温度を固定すると逆方向も同じ確率なので、対数の差が0になります。

**引数と役割**

| 引数 | 値と使い方 |
|---|---|
| `cur` | 採用中の目盛り。読むだけにする |
| `next` | `cur` のコピー。試したい目盛りを書き込む |
| `rng` | ソルバーの乱数生成器。`integer(2)` は0か1を等確率で返す |
| `ctx` | 実行情報。`temperature` は今回の温度、`phase` は探索・準備・採取の区別。`chain` は対象の鎖番号、`population` は全鎖の現在値、`revision` は評価条件を識別する番号 |

**ソルバー内部の流れ（疑似コード）**

`run` は試行を新しく始めるとき、温度を計算して `propose` に渡します。下の `trial` は一回の試行についてソルバーが保存しておく情報をまとめたものです。`pending` はまだ判定の済んでいない試行があることを表します。

```cpp
// 疑似コード　run での候補の作成、保存、再開
if (!pending) {
    trial.next = cur;
    trial.temperature = temperature();      // 今の探索の進み具合から決める
    ctx.temperature = trial.temperature;
    trial.ratio = propose(cur, trial.next, rng, ctx);
    trial.log_u = rng.log_uniform();
    pending = true;
}

bool accepted = false;
if (trial.ratio != -INFINITY) {
    if (!evaluate_some(trial.next, budget)) {
        return;                             // pending のまま今回の実行を終える
    }
    double score = progress.sum;
    double limit = (now - score) / trial.temperature + trial.ratio;
    accepted = trial.log_u <= limit;
    update_best(trial.next, score);
    if (accepted) {
        cur = trial.next;
        now = score;
    }
}
pending = false;                            // 採否が決まったので次の提案へ
```

**初めて試すとき**　実行例の `propose` は温度が0.5を超えていれば幅1か2、それ以外なら幅1で、左右に等確率で動かします。目盛り0から左へ出た場合は負の無限大を返し、採点を飛ばします。有効な提案なら `trial.ratio` は0です。

**途中で止まったとき**　`evaluate_some` が採点を終えられなければ、同じ条件と段階で再開したときに先頭の `if` を飛ばします。同じ候補、温度、乱数を使うので、`propose` の呼び直しはありません。標準の観測モデルなら途中までの合計も再利用します。下の実行例のような自作の評価関数は、一度呼び出したら関数の途中で分割されません。

**判定するとき**　`now` は今の総点です。目盛り1から3へ動くと4から0へ改善するので採用されます。3から2へ戻ると1点悪化するため、温度 $T$ なら確率 $\exp(-1/T)$ で採用されます。採否によらず、`update_best` は評価した候補が最小点を更新したか調べます。`solve` が返すのは、その最良候補です。

**実行例**　`c14_v17.cpp`

```cpp
// つまみ位置を調整する。探索の前半は二目盛りの移動も許す。
#include "mcmc_estimator_v17.hpp"
using S = McmcEstimator<int>;

double propose(const int& cur, int& next, S::Rng& rng, const S::MoveContext& ctx) {
    const int width = ctx.temperature > 0.5 && rng.integer(2) == 0 ? 2 : 1;
    next = cur + (rng.integer(2) == 0 ? -width : width);
    if (next < 0 || next > 4) return -std::numeric_limits<double>::infinity();
    return 0.0;  // 有効な移動は、同じ温度での逆向き確率と等しい
}

int main() {
    auto energy = [](int x) {
        assert(0 <= x && x <= 4);
        return static_cast<double>((x - 3) * (x - 3));
    };
    S::Param option;
    option.start_temperature = 1.0;
    option.end_temperature = 0.1;
    auto fit = S::make_session({0}, energy, propose, option);
    const auto r = fit.solve(S::Budget::for_steps(500));
    if (!r.state) return 1;
    std::cout << *r.state << ' ' << r.energy << ' ' << r.report.steps << '\n';
}
```

**出力例**

```text
3 0 500
```

**出力を読む**　最良の目盛り3、最小の点数0、完了した試行500回です。この回数には、範囲外を引いた回も含まれます。

**注意**　直接渡した関数の戻り値は数値です。`false` と書くと0に変換されて、候補を採点してよいという意味になります。無効を伝えるには負の無限大を使います。真偽値で書くなら、対称な提案であることを確かめて `symmetric_move` で包みます。ここに示した通常の関数はセッションでの探索専用です。標本採取用には `symmetric_move`、`hastings_move`、または安全性を確認済みの提案型を用意します。下位の `engine.run(phase, model, propose, budget)` に直接渡すときは、採取に適した提案かどうかを利用者が判断します。

### 8.6　自作した提案の実行状況を知り、開始条件を決める

次の三つは、提案を関数オブジェクトとして書く場合に追加できる任意のメソッドです。関数オブジェクトとは、`operator()` が定義され、関数のように呼び出せる構造体などのことです。

| ソルバーが呼び出すもの | 呼び出す時点 | 直接渡した型に定義した場合 | `symmetric_move` や `hastings_move` で包んだ型の内側に定義した場合 |
|---|---|---|---|
| `feedback` | 一試行の採否決定後 | 呼ばれる | 内側へ転送される |
| `validate` | セッションの作成時と再開始時 | 開始状態ごとに呼ばれる | 内側には転送されない |
| `warmup_size` | セッションの作成時と再開始時 | 準備量を明示していなければ呼ばれる | 内側には転送されない |

#### C15. feedback　自分が出した候補は、実際に採用されたか

**目的**　提案関数は「次に何を試すか」を決めます。この時点ではソルバーが採用するか分かりません。判定が終わってから結果を受け取るメソッドが `feedback` です。例えば、なかなか状態が変わらない理由を、範囲外の提案が多いのか、採点後の棄却が多いのかに分けて調べられます。

**例題**　現在地は0〜4の整数で、毎回左右のどちらかに一歩動こうとします。範囲内なら全て同じ点数なので必ず採用され、範囲外なら棄却される設定です。100回の試行を行い、完了回数、採用回数、範囲外の回数を自分で数えます。

**ソルバー内部の流れ（疑似コード）**

`TrackedStep::operator()` が左右のどちらかを選び、範囲外なら利用者のカウンタ `outside` を増やして `false` を返します。`symmetric_move` で包んだ提案を `move` とします。ソルバーがその結果を処理する順番を見てください。

```cpp
// 疑似コード　run で現在地を更新してから feedback を呼ぶ
auto next = states[chain];
double ratio = move(states[chain], next, rng, ctx);   // この時点では採否は未定
bool accepted = false;
if (ratio != -INFINITY) {
    double score = evaluate(next);
    accepted = decide(energies[chain], score, ratio, ctx.temperature);
    if (accepted) {
        states[chain] = next;
        energies[chain] = score;
        ++report.accepted;
    }
}

// 無効な提案もここへ来る。ctx.population は更新後の states を参照する。
move.feedback(accepted, ctx);
++report.steps;
```

`states[chain]` は今回の鎖の現在地、`energies[chain]` はその点数です。`decide` は総点と乱数から採否を決める処理をまとめた名前です。`feedback` は採用時の代入より後にあるので、`ctx.population[ctx.chain]` で判定後の現在地を読めます。範囲外のときは採点を飛ばしますが、`feedback(false, ctx)` には到達します。

開始位置の初回評価では呼ばれません。試行が評価途中で止まった場合も、再開して採否が決まるまで通知されません。標本を採る場合は `feedback` の後で記録間隔を判定します。

この例では `symmetric_move` が内側の `TrackedStep::feedback` に通知を転送します。戻り値は使わないので、回数を残すために利用者の `counts` を参照で渡します。

**実行例**　`c15_v17.cpp`

```cpp
// 探索で提案した回数、受理した回数、範囲外で止めた回数を調べる。
#include "mcmc_estimator_v17.hpp"
using S = McmcEstimator<int>;

struct Counts { int tried = 0, accepted = 0, outside = 0; };
struct TrackedStep {
    Counts& counts;
    bool operator()(const int& cur, int& next, S::Rng& rng, const S::MoveContext&) {
        next = cur + (rng.integer(2) == 0 ? -1 : 1);
        if (0 <= next && next <= 4) return true;
        ++counts.outside;
        return false;
    }
    void feedback(bool accepted, const S::MoveContext&) {
        ++counts.tried;
        if (accepted) ++counts.accepted;
    }
};

int main() {
    Counts counts;
    auto move = S::symmetric_move(TrackedStep{counts});
    auto fit = S::make_session({0}, [](int) { return 0.0; }, std::move(move));
    const auto r = fit.solve_view(S::Budget::for_steps(100));
    std::cout << counts.tried << ' ' << counts.accepted << ' ' << counts.outside << '\n';
    std::cout << r.steps << ' ' << r.accepted << ' ' << r.evaluations << '\n';
}
```

**出力例**

```text
100 89 11
100 89 90
```

**出力を読む**　1行目は自分で数えた「完了100、採用89、範囲外11」です。2行目はソルバーの「完了100、採用89、評価90」です。評価90回の内訳は、開始位置を採点した1回と、範囲内を採点した89回です。11回の無効な提案が評価回数に入らず、完了回数には入ったことが分かります。

**注意**　実際の問題では、範囲内の提案も棄却され得ます。`accepted=false` だけから理由を判断せず、範囲外など自分で判別できるものを提案時に別に数えます。全体の受理率だけが必要なら戻り値の `Report` で足ります。標本採取中は診断結果を記録しても、過去の受理率に応じて提案分布を変え続けないようにします。調整するなら `ctx.phase` を確認し、探索や準備の間に行います。例の `counts` のように参照で渡した変数は、セッションの使用が終わるまで保持します。

#### C16. validate　正しい状態から始めているかを確かめる

**目的**　独自の状態や提案では、ライブラリは利用者の問題で何が合法かを知りません。開始位置が配列の添字に使えるか、順列に重複がないかなど、探索に入る前に検出したいミスを `validate` に書けます。

**例題**　位置を0〜4の整数で持ちます。異なる開始点から並行して候補を試すため、一つの出発点から始まる探索系列を一つの「鎖」と数えます。初めは位置0と4の2鎖です。途中で探索を最初からやり直し、今度は位置2、1、4の3鎖にします。何回検査されるでしょうか。

**ソルバー内部の流れ（疑似コード）**

`make_session` は、セッションの構築時にも `restart` を呼びます。下のループの対象は、利用者が指定した開始状態の列 `initial` です。

```cpp
// 疑似コード　restart で開始状態を調べる
// セッションを作るときも、開始位置を指定し直すときもここを通る。
void restart(const auto& initial) {
    if constexpr (has_validate) {          // 提案型に validate があれば
        for (const auto& state : initial) {
            move.validate(state);         // 開始位置を一つずつ検査
        }
    }
    engine.initialize(initial);           // 新しい開始位置と探索履歴を設定
    // 続いて、標本採取前の準備回数を決める。
}
```

`has_validate` は提案型に `validate(state)` があるかをコンパイル時に判定する部分の略です。最初の `make_session({0, 4}, ...)` で2回、`fit.restart({2, 1, 4})` で3回呼びます。どちらの時点でも、まだ開始位置の採点はしていません。

続く `solve_view` で100回試す間、ソルバーは新しい候補を作るために提案型の `operator()` を呼びます。このループには戻らないので `validate` の回数は増えません。

**実行例**　`c16_v17.cpp`

```cpp
// 各探索の出発点を検査し、検査関数が呼ばれた回数も表示する。
#include "mcmc_estimator_v17.hpp"
using S = McmcEstimator<int>;

struct Checked {
    int& calls;
    void validate(const int& x) const {
        ++calls;
        assert(0 <= x && x <= 4);
    }
    double operator()(const int&, int& next, S::Rng& rng, const S::MoveContext&) const {
        next = rng.integer(5);  // 各試行でも提案側で範囲を守る
        return 0.0;
    }
};

int main() {
    int calls = 0;
    auto energy = [](int x) { return static_cast<double>(x); };
    auto fit = S::make_session({0, 4}, energy, Checked{calls});
    std::cout << calls << ' ';
    fit.restart({2, 1, 4});
    std::cout << calls << ' ';
    fit.solve_view(S::Budget::for_steps(100));
    std::cout << calls << '\n';
}
```

**出力例**

```text
2 5 5
```

**出力を読む**　順に、構築直後の2、再開始後の5、探索後の5です。`validate` は初期状態の検査です。探索中にも範囲を守るため、提案関数は `rng.integer(5)` を使い、0以上5未満だけを生成しています。

**注意**　`validate` の戻り値は使われません。`false` を返しても開始を中止する合図にはなりません。例の `assert` は開発中の誤りを検出し、`NDEBUG` が定義されると無効になります。提案型を直接セッションへ渡すことも重要です。`symmetric_move` と `hastings_move` は内側の `validate` を転送せず、下位APIの `reset` は提案型を受け取りません。

#### C17. warmup_size　記録を始めるまでの準備回数を決める

**目的**　確率を推定するとき、開始点の影響を弱めたり、動かす幅を調整したりするために、先に何回か状態を動かして結果を記録しない期間を設けます。これを準備、またはウォームアップと呼びます。`warmup_size` は、自分で作った提案の既定の準備回数を決めるメソッドです。

**例題**　候補は0と1で、どちらの点数も同じです。0から始める系列と1から始める系列の2本の鎖を使い、1鎖あたり20回に相当する準備量を指定します。最初の呼び出しで30回、次の呼び出しで15回だけ動かせるとき、標本は何件得られるでしょうか。この例の20は処理の順序を調べるために決めた数です。実問題で準備が足りているかは、開始点や準備回数を変えて推定値がどう動くかで確かめます。

**ソルバー内部の流れ（疑似コード）**

`warmup_size` の仕事は準備回数を決めることです。準備を実行するのは、後から `sample` や `sample_each` が呼ばれたときです。`chains` は開始状態の数、`target` は全ての鎖を合わせた目標回数、`left` は残り回数です。

```cpp
// 疑似コード　restart で準備量を決め、sample_each で消化する
// セッションを作ったとき、または restart したときに一度決める。
if (param.warmup_steps.has_value()) {
    target = *param.warmup_steps;          // 明示した0も優先する
} else if constexpr (has_warmup_size) {
    target = std::as_const(move).warmup_size(chains);
} else {
    target = 512 * chains;
}
left = target;

// sample_each が呼ばれるたびに、残っている分だけ準備する。
if (left > 0) {
    auto warm = run_warmup(min(left, budget.remaining_steps));
    left -= warm.steps;                    // 実際に完了した回数だけ引く
    budget.remaining_steps -= warm.steps;
}
if (left == 0 && budget.available()) {
    run_sample(budget, emit);              // 残った予算で標本を採る
}
```

`has_warmup_size` は、提案型に読み取り専用で呼べる `warmup_size(chains)` があるかを表します。`run_warmup` と `run_sample` は、内部の `run` をそれぞれ準備と採取の段階で実行する処理の略です。時間制限もある場合は同じ期限を使います。

| タイミング | 使える回数 | 準備に使う回数 | 終了時の `left` | 得た標本 |
|---|---:|---:|---:|---:|
| 作成時に `warmup_size(2)` が40を返す | まだ実行しない | 0 | 40 | 0件 |
| 1回目の `sample` | 30 | 30 | 10 | 0件 |
| 2回目の `sample` | 15 | 10 | 0 | 5件 |

この例の採取間隔は1です。2回目の `sample` は、1回目に残した10から再開します。標準の数値提案では、全変数が固定なら0、それ以外は512と「64 × 動かせる変数の数 × 鎖数」の大きい方が `warmup_size` の返す既定値です。

**実行例**　`c17_v17.cpp`

```cpp
// 何回の準備の後、何件の標本を得られるかを調べる。
#include "mcmc_estimator_v17.hpp"
using S = McmcEstimator<int>;

struct Coin {
    static constexpr bool sampling_safe = true;
    std::uint64_t warmup_size(std::size_t chains) const {
        return 20ULL * chains;  // 全ての鎖を合わせた準備回数
    }
    double operator()(const int&, int& next, S::Rng& rng, const S::MoveContext&) const {
        next = rng.integer(2);  // 0と1を等確率で提案
        return 0.0;
    }
};

int main() {
    auto energy = [](int) { return 0.0; };
    auto fit = S::make_session({0, 1}, energy, Coin{});
    auto project = [](int x) { return static_cast<double>(x); };
    for (int steps : {30, 15}) {
        const auto r = fit.sample(S::Budget::for_steps(steps), project);
        std::cout << r.report.steps << ' ' << r.warmup_remaining
                  << ' ' << r.summary.count() << '\n';
    }
}
```

**出力例**

```text
30 10 0
15 0 5
```

**出力を読む**　各行は、今回の完了試行数、残り準備回数、今回得た標本数です。最初の `30 10 0` は、探索の失敗を意味しません。同じセッションで続けると `15 0 5` となります。毎回セッションを作り直すと、30回の予算を何度使っても40回の準備が終わりません。

**注意**　`Coin` は今の値にかかわらず0と1を等確率で提案するため、逆向き確率も同じです。`sampling_safe = true` は、提案の正しさを利用者が確認したという宣言です。ソルバーが確率の式を検証するわけではありません。`symmetric_move` や `hastings_move` で包む場合は内側の `warmup_size` は転送されないので、回数を変えたい場合は `Param::warmup_steps` を明示します。観測の変更後や `solve` で一回以上の試行を完了した後は、次の採取に向けて準備残量が目標値に戻ります。このときは保存した目標を使うため、`warmup_size` を呼び直しません。

### 8.7　手元で推定結果を確認する

#### C18. operator<<　自分で定義した状態を結果と一緒に表示する

**目的**　推定結果の点数だけを見ても、どんな答えが選ばれたのかは分かりません。座標や順列などを自作の構造体で表す場合、`operator<<` を定義すると、ソルバーの結果を一行出力するだけで、中身まで確認できます。

**例題**　縦横5マスの盤面で、ある一マスを探します。行も列も0から4までで、左上を行0、列0とします。ここでは動作確認のため、正解を行2、列3と決めておきます。候補から正解まで、上下左右に最短で何歩必要かが点数です。左上の点数は、下へ2歩、右へ3歩で合計5です。正解なら0です。

**ソルバー内部の流れ（疑似コード）**

`Position` は行 `row` と列 `col` の組です。`draw` でマスを選び、`energy` で正解までの歩数を求めます。`solve_view` が500回試す間には表示用の関数は動きません。戻り値は実行状況を表す `Report` です。

最良のマスを見るために、利用者が `std::cout << fit.best()` と書いたときの処理を追います。`best()` の返す `Best` には、保存した状態へのポインタと点数が入っています。

```cpp
// 疑似コード　Best の operator<< と debug_value の処理
// 状態の型に合う出力処理を選ぶ。ここでは Position の経路だけを示す。
void debug_value(auto& out, const auto& value) {
    if constexpr (requires { out << value; }) {
        out << value;                // 利用者が定義した関数が (2,3) を書く
    }
}

// Best 用の出力処理。out は利用者が指定した出力先。
out << "Best{state=";
if (best.state) {
    debug_value(out, *best.state);
} else {
    out << "none";
}
out << ", energy=" << best.energy << '}';
```

`McmcState::debug_value` は、`out << value` と書けるかをコンパイル時に判定します。自分で定義した関数が担当するのは座標の部分だけです。渡された `out` に書き、同じ `out` を返すと、ライブラリが続けて点数を書けます。

**実行例**　`c18_v17.cpp`

```cpp
// 格子上の候補を結果と一緒に表示し、座標の順序を確かめる。
#include "mcmc_estimator_v17.hpp"

struct Position {
    int row, col;
    friend std::ostream& operator<<(std::ostream& out, const Position& s) {
        return out << '(' << s.row << ',' << s.col << ')';
    }
};

int main() {
    using S = McmcEstimator<Position>;
    auto energy = [](const Position& s) {
        return static_cast<double>(std::abs(s.row - 2) + std::abs(s.col - 3));
    };
    auto draw = [](const Position&, Position& next, S::Rng& rng, const S::MoveContext&) {
        next = {rng.integer(5), rng.integer(5)};
        return 0.0;
    };
    auto fit = S::make_session({Position{0, 0}}, energy, draw);
    fit.solve_view(S::Budget::for_steps(500));
    // 実行例として標準出力へ。提出プログラムでの診断には std::cerr を使う。
    std::cout << fit.best() << '\n';
}
```

**出力例**

```text
Best{state=(2,3), energy=0}
```

**出力を読む**　`state=(2,3)` の左が行、右が列です。右に続く `energy=0` と合わせると、正解のマスまであと0歩だと分かります。行と列を逆に出力していれば、正解に着いたのに `(3,2)` と表示されるため、採点と表示のどちらが間違っているのかを切り分けられます。

**設計のコツと注意点**

- `operator<<` は与えられた `out` に書きます。中で `std::cout` に固定したり、末尾に改行を入れたりすると、診断を `std::cerr` に送りたいときや、点数と一行にまとめたいときに困ります。
- `none` はまだ表示できる最良候補がない場合です。`<unprintable>` は候補はあるものの、その型を表示する方法が見つからなかった場合です。`size()` と添字が使える型には、直接出力できなくても先頭20要素まで表示する処理があります。自分で表示方法を定義した型は、その実装が優先されます。
- `best()` が指す状態は次の実行や変更までに読み終えます。更新前の結果も保存するには、`solve` が返す `Result` を値で持っておきます。`Result` の出力でも同じ `operator<<` が使われます。

### 8.8　自分の問題に移す練習

**問い**　装置の型番が消えており、A型かB型か分かりません。工場の出荷品から無作為に選んだ装置で、出荷比率はA型80%、B型20%です。動作試験に成功する確率はA型なら25%、B型なら75%で、試験を一回行うと成功しました。次に使う部品を一つ選びます。A専用品をB型に取り付けると10分、B専用品をA型に取り付けると6分の手戻りが発生します。型が合えば手戻りはありません。共用品ならどちらにも使えますが、必ず調整に3分掛かります。平均して余計な時間が最も短くなるのはどれでしょうか。

**まず、何が起きたかを説明する**　装置の種類を状態にし、試験の成功を値1の観測として登録します。`prior` が出荷比率を採点し、`predict` が型ごとの成功確率を返し、`loss` が実際に成功したことを採点します。A型で成功する割合は $0.8\cdot0.25=0.20$、B型で成功する割合は $0.2\cdot0.75=0.15$ です。成功した装置に絞ると、A型が $4/7$、B型が $3/7$ になります。型を当てる問いなら、`solve` で両方の候補を採点したときに選ばれるA型が答えです。

**次に、どの部品を選ぶかを考える**　手戻りの時間は、装置が何型かを推定するための証拠にはなりません。三つの部品をそれぞれ選んだときに余計に掛かる時間を、推定した型ごとに計算します。

| 選ぶ部品 | A型なら | B型なら | 平均で余分に掛かる時間 |
|---|---:|---:|---:|
| A専用 | 0分 | 10分 | $0\cdot4/7+10\cdot3/7=30/7$ 分、約4.29分 |
| B専用 | 6分 | 0分 | $6\cdot4/7+0\cdot3/7=24/7$ 分、約3.43分 |
| 共用 | 3分 | 3分 | $3\cdot4/7+3\cdot3/7=3$ 分 |

したがって、選ぶ部品は**共用品**です。型番を一つに決めてからその専用品を選ぶと、この答えを見落とします。

**コードに移すには**　C03の例Bで、試験を採点する処理はそのまま使います。変更するのは標本の集計と出力です。

1. `sample` に渡す関数の戻り値を変えます。標本の型がAなら `std::array<double, 3>{0, 6, 3}`、Bなら `std::array<double, 3>{10, 0, 3}` を返します。並びはA専用、B専用、共用です。
2. ソルバーは各列を別々に平均するので、`r.summary.mean()` に値があれば、その配列の最小成分を探します。例Bの最後の出力行を外し、平均の有無を確認した後で `const auto& cost = *r.summary.mean();` として配列を取り出します。
3. `std::cout << std::min_element(cost.begin(), cost.end()) - cost.begin() << std::endl;` で最小成分の番号を出力します。共用品を選ぶと、0始まりの番号2が表示されます。

AとBを全て列挙できるこの小問では、上の手計算が実装を検査する基準になります。

自分の問題でも、まず「観測を説明するための式」と「答えを提出した後に払う費用」を紙に分けて書きます。前者は候補の採点に、後者は標本を受け取った後の集計に使います。小さな問題で両方の答えを手計算できれば、推定が間違ったのか、推定した結果の使い方が間違ったのかを別々に確かめられます。

## 復習　手元の問題に移す

### 登録から実行まで

| 何を決めるか | 書き方 | 確認するところ |
|---|---|---|
| 実数の初期値と範囲 | `p.real(initial, lower, upper, scale)` | 返る添字で `s.real` を読む。有限区間で幅の指定を省くと、可動範囲の10%が基本の移動幅 |
| 整数、番号 | `p.integer(initial, lower, upper)`、`p.category(initial, count)` | どちらも `s.discrete` を読む。整数は両端を含み、カテゴリは0始まり |
| 一行の測定 | `Observation<Input>` | 入力、実測値、誤差尺度、重みの順。最後の二つは既定で1。重み0ならその行の予測と採点を省く |
| 何を最小にするか | `make_observation_model(rows, predict, loss, prior)` | 末尾二つを省略すると正規損失、事前項0。`prior` は一候補の総評価で一回 |
| 誰が計算状態を持つか | `make_numeric_session(p, model, param, move_param, chains)` | 最初の二引数だけでも使える。継続するときは同じセッションを使う |
| いつ止めるか | `Budget::for_steps(n)`、`Budget::for_us(us)`、`Budget::until(end, n)` | 固定遷移数、作成時からの時間、絶対期限と遷移数上限の併用。実行中の関数は強制停止されない |

### 予算が少ないときの確認順

1. `report.has_estimate` で、現行の条件で有限の候補があるかを見ます。`solve` の結果を使うなら `state` を確認します。
2. `report.synchronized` で、保持している候補の初期評価や再評価が済んだかを見ます。同期の途中でも一部の評価が済んでいれば、推定値がある場合があります。
3. `report.steps` は完了した遷移の数、`report.accepted` は受理した数です。遷移0回なら受理率の割り算をしません。
4. 標本が目的なら `warmup_remaining()`、`report.emitted`、`summary.count()` を見ます。平均は1件から、分散は2件から使えます。
5. 推定結果を後で使うなら `solve` で値を保存します。`solve_view` が返すのは `Report` です。直後に `best()` から読んだ状態へのポインタは次の実行や変更を越えて保持しません。

### どの設定を変えるか

| 設定 | 既定値 | 効果 |
|---|---|---|
| `Param::seed` | 1 | 乱数の初期値。実行条件を固定して開始点の影響を比べるときに使う |
| `Param::warmup_steps` | 未指定 | 標準の数値提案では可動変数がなければ0、それ以外は512と「64 × 可動変数数 × 鎖数」の大きいほう。0を明示すると準備を省く |
| `Param::sample_stride` | 1 | 鎖ごとに何遷移につき一つ記録するか。正の値を使う |
| `Param::start_temperature`、`end_temperature` | 1、0.001 | 探索時の温度。準備と採取の温度は1 |
| `Param::cooling_steps`、`cooling_deadline` | 0、最大時刻 | 探索の冷却計画。複数回に分けるときは最初から総予定を決めておく |
| `Param::observation_check_interval` | 32 | 観測項を何個処理するごとに時計を見るか。一行が重いときは1も試す |
| `MoveParam::adapt`、`cauchy` | どちらも有効 | 移動幅の調整と、探索で大きな変更を混ぜる機能。標本採取中は幅を適応させない |
| `MoveParam::stretch_probability`、`difference_probability` | 0.3、0 | 準備・採取中にほかの鎖を使う提案。伸縮には2鎖以上、差を使う提案には3鎖以上が必要 |

`Param` は実行の設定、`MoveParam` は標準の候補生成の設定です。変数の範囲や初期値の宣言には複数形の `Parameters` を使います。観測数、未知変数の数、入力の範囲に応じて、まず小さな問題で設定を一つずつ試してください。

### 困ったときに戻る場所

| 症状 | 最初に確かめること | 読む節 |
|---|---|---|
| 係数が上限に張り付く | 範囲、入力単位、固定した変数、区別できる入力があるか | 01〜04 |
| 観測を増やすとかえって事前知識が強くなる | `prior` を行損失の中で加えていないか | 06、06B |
| 結果が空のまま | 予算が残っているか。全ての初期候補が禁止状態か | 09、11B、11C、29C |
| ターンが進むほど遅い | 行の二重登録、観測総数、候補一つの計算時間 | 11〜13、25 |
| 標準偏差が上限へ行く | 未知の尺度の対数項が含まれているか | 14〜16 |
| 表示した確率が1を超える | ロジットや平均件数の対数を表示していないか | 17〜18 |
| 予測平均が空 | `warmup_remaining` と `summary.count()` を確認 | 21〜22 |
| 係数を平均して予測した値と結果が違う | 非線形変換の前と後のどちらで平均したか | 21B |
| 同じ問題でも鎖ごとに回答が違う | 初期値、識別不能な組、離れた峰、鎖当たりの予算 | 08、23 |
| 制約を満たす候補がほぼ出ない | 初期値を実行可能にし、制約を保つ変更を設計する | 26〜28 |

### 実装を終えたら

1. 真の係数を使って作った練習データを、手元の入力と観測値の記録に置き換えます。予測関数から正解を参照していないか確かめます。
2. 初期状態と候補を一つずつ手で採点します。単位、重み、事前項、制約が想定どおりか確認します。
3. 小さい固定回数で `state`、`report`、必要なら標本数を確認します。`std::cerr` には結果オブジェクトをそのまま出力できます。
4. 最後に実時間で測り、初回評価や準備だけで時間を使い切った場合の出力も決めます。細かい設定や引数で迷ったら、巻末のAPI一覧から調べられます。

## 巻末　仕組みを理解するための補足

普段はここを飛ばしても構いません。提案幅、受理率、鎖を増やした効果が予想と違うときに、どの段階で何が行われているかを調べます。

### 補足1　一試行の流れ

各鎖は状態と評価値を持ちます。単一スレッドで鎖を順番に進め、一回に一つの鎖を更新します。

1. 今回の鎖の状態を候補へコピーし、提案関数を呼びます。
2. 範囲外など提案の段階で棄却が決まれば、候補の評価を省きます。
3. 評価する場合は、全評価または `candidate` で候補の評価値を求めます。
4. 温度、評価値の差、提案比、乱数から採否を決めます。最良候補の記録は受理とは別に更新します。
5. 完了した遷移を数え、採取の時期なら現在状態を出力します。他の鎖の手番へ進みます。

現在の状態を $s$、候補を $s'$、温度を $T$、提案の確率または密度を $q$ とします。 $U$ は0より大きく1以下の一様乱数です。提案関数の返す対数比を $H$ とすると、判定は次の式です。

$$H=\log\frac{q(s\mid s')}{q(s'\mid s)}$$

$$\log U\leq\frac{E(s)-E(s')}{T}+H$$

対称提案では $H=0$ です。この場合、評価値の小さい候補は受理されます。評価値が1大きい候補は、温度1なら約36.8%の確率で受理されます。温度が低いほど悪化を受け入れにくくなります。非対称提案では改善する候補が棄却される場合もあるので、最良候補と現在の鎖の位置を分けます。

| 区間 | 温度 | 標準提案の扱い | 用途 |
|---|---|---|---|
| `Search` | 指定に従い変化 | 遠くへの変更や反対方向の再試行を使う | 焼きなましによる最良候補の探索 |
| `Warmup` | 1 | 変更幅を調整できる | 初期状態の影響を弱める準備 |
| `Sample` | 1 | 適応を止め、固定した提案規則で遷移 | メトロポリス・ヘイスティングス法による標本採取 |

探索は最適化専用の動作を含みます。探索の軌跡をそのまま事後標本に使いません。また、採取で受理した状態だけを残すと、同じ状態に留まる時間が失われ、出現割合が変わります。

### 補足2　冷却と座標の移動

探索の進み具合を0から1に収めた値を $r$ とし、開始温度を $T_ {0}$、終了温度を $T_ {1}$ とします。

$$T=T_ {0}\exp\left(r\log\frac{T_ {1}}{T_ {0}}\right)$$

期限指定では時間、回数指定では完了した探索遷移数から $r$ を計算します。冷却期限が既に開始時刻以前なら終端温度を使います。

| `MoveParam` | 既定 | 対象 |
|---|---|---|
| `adapt` | true | 探索と準備で実数・整数の変更幅を調整 |
| `difference_probability` | 0 | 準備と採取で、他の二鎖の差に沿う提案の確率 |
| `cauchy` | true | 探索で大きな移動も出やすい分布を使う |
| `stretch_probability` | 0.3 | 準備と採取で、別の鎖を中心に実数座標を伸縮する確率 |

- **座標の順序**　固定座標を除きます。可動実数があれば鎖ごとに開始位置を無作為に決め、単一座標の候補を巡回して作ります。離散だけの場合は、探索では無作為に選び、準備と採取では順に巡回します。
- **探索の移動**　実数や整数では、既定で正規乱数の比を使い、遠くも試せるようにします。通常の移動が棄却された後、同じ鎖の次の探索機会に一度だけ反対方向を試す場合があります。
- **実数の境界**　準備と採取の単一座標変更では境界で反射します。探索や集団提案では範囲を外れた候補を棄却します。
- **整数**　初期幅は区間幅の10%と1の大きい方です。移動量を丸め、0になる場合の90%を符号に応じた1または−1へ変えます。残る移動量0では評価を省き、幅の調整では受理として扱います。
- **カテゴリ**　探索では異なるIDを一様に選びます。準備と採取では90%で別ID、10%で全IDから一様に選びます。二種類のときも毎回の反転に固定されません。
- **全固定**　既定の準備は0です。初期評価後に同じ状態を繰り返し再評価せず、採取時期にはその状態を記録できます。

移動幅の調整は座標ごとに行い、同じ座標の幅は全鎖で共有します。実数は8回、整数は32回の対象試行で集計した受理率を $r_ {a}$ とし、幅を $\exp(r_ {a}-0.44)$ 倍します。下限は初期幅の $10^{-9}$ 倍、上限は1,000倍です。`Sample` では調整を止めます。

### 補足3　複数鎖の情報を使う提案

どちらの確率も非負で合計1以下にします。可動実数があり、必要な鎖数を満たす場合に準備と採取で使います。適用できない場合や、集団提案が選ばれない場合は座標変更を使います。

**伸縮提案**　2鎖以上で、他の1鎖の位置 $y$ を選びます。動かす実数部分を $x$、その次元数を $d$ とします。一様乱数 $u$ を0以上1未満で取り、次のように動かします。

$$z=\frac{(1+u)^2}{2},\qquad x'=y+z(x-y)$$

受理判定へ加える補正は $(d-1)\log z$ です。固定実数は $d$ に含めません。

**差分方向の提案**　3鎖以上で対象以外の二つを順序付きで等確率に選びます。その差を $2.38/\sqrt{2d}$ 倍して対象に加え、実数座標ごとに移動幅の0.001倍を標準偏差とする小さな正規乱数も加えます。

集団提案は実数部分だけを変更します。離散座標もあるのに集団提案だけを使うと、離散部分が動かない場合があります。全鎖が同じ位置から伸縮だけを使う場合も、初期位置から離れられません。

## 巻末　実習で使うAPIと設定の一覧

自分で定義する関数の引数や検算方法を知りたいときは第8部、ライブラリを呼ぶときの仕様はこの一覧から探せます。

| 内容 | 参照する節 | 練習する実習 |
|---|---|---|
| Parameters と McmcState　未知変数を登録する | A01 | 01〜03、07、08 |
| Observation と ObservationModel　観測行・予測・重み・事前項 | A02 | 04、04B、06、13、19 |
| 標準損失と直接計算　何をそのまま渡せるか | A03 | 04〜06B、17〜18B |
| make_numeric_session と make_session　構築して保持する | A04 | 01、23、26、29 |
| solve・solve_view・best　結果、寿命、停止理由 | A05 | 09、11B、11C、29C |
| Budget と Param　回数・時間・冷却・標本間隔 | A06 | 09〜10 |
| 観測や既知情報の変更　いつ何を無効にするか | A07 | 11〜13、22 |
| sample・sample_each・Moments　平均、分散、分割集計 | A08 | 21〜23B |
| Domain・NumericMove・MoveParam　提案幅と複数鎖 | A09 | 23、29B |
| 独自状態・symmetric_move・hastings_move・Rng | A10 | 26〜29B |
| 全体評価・candidate・append_energy　総点と増分 | A11 | 25、32 |
| reset・run・observe・refresh　実行段階を手動で管理する | A12 | 30〜32 |
| 計算量と期限　処理が途中で止まった場合 | A13 | 09、25、32 |
| 出力の選び方　何の誤差や費用を最小化するか | A14 | 06B、21B、23B、33 |

型の表記は `using S = McmcEstimator<>;`、`using Fit = decltype(fit);` とします。独自状態では `S` を `McmcEstimator<MyState>` に替えます。`fit` はセッションを持つ変数名です。引数一覧にある `rows` と `initial` は、それぞれ観測行と初期状態の `std::vector` を表します。

### A01. Parameters と McmcState　未知変数を登録する

以下では `S` を `McmcEstimator<>` の型別名、`p` を `S::Parameters` の変数とします。`McmcState` は `std::vector<double> real` と `std::vector<std::int64_t> discrete` を持ちます。

| 宣言 | 返る添字の使い先 | 仕様 |
|---|---|---|
| `p.real(initial, lower, upper, scale = 0)` | `s.real[id]` | 上下限を含む実数。初期値は区間内の有限値 |
| `p.integer(initial, lower, upper)` | `s.discrete[id]` | 上下限を含む整数。隣り合う数値が近い意味を持つ場合 |
| `p.category(initial, count)` | `s.discrete[id]` | 0から `count - 1` までの種類。`count` は正 |
| `p.initial()` | 状態への読み取り専用参照 | すべての登録済みの初期値。別の開始点を作るならコピーして編集 |
| `p.domain()` | `Domain` への読み取り専用参照 | 値域や標準の移動幅。独自に数値提案を組み立てる場合に使う |

実数と離散は別々に0から数えます。実数、種類、整数、実数の順で登録した場合、格納先は `real[0]`、`discrete[0]`、`discrete[1]`、`real[1]` です。宣言で得た添字をそのまま使えば、変数を追加したときも対応を保ちやすくなります。

`real` の `scale` は一度に動かす量の目安です。省略または0なら有限区間の幅の10%から始めます。無限の側がある場合は正の有限な幅を指定します。上下限が等しい変数と1種類だけのカテゴリは固定され、添字を持ちます。整数は絶対値と上下限の差がともに10億以下の範囲を想定します。カテゴリも離散変数として同じ範囲を守ります。

登録メソッドの戻り値は `std::size_t` です。実数の引数は `double`、整数の値と両端は `std::int64_t`、カテゴリの個数は `int` です。`p.initial()` が返すのは `const State&`、`p.domain()` は `const Domain&` です。別の開始点を作るときはコピーします。セッションを作った後で `p` を編集しても、構築済みのセッションの次元や範囲は変わりません。

### A02. Observation と ObservationModel　観測行・予測・重み・事前項

標準の `S::Observation<Input>` は次の順番の集成体です。例として `{2.0, 5.1, 0.2, 1.0}` を考えます。

| フィールド | 型・既定値 | 例の意味 |
|---|---|---|
| `input` | `Input` | 入力2.0。数、固定長配列、経路などを選べる |
| `value` | `double` | 測定した5.1 |
| `scale` | `double`、1 | Gaussianの標準偏差、またはHuberの尺度0.2 |
| `weight` | `double`、1 | この行を通常の1倍の重みで加える |

独自の行型には `input` と、選んだ損失が読むフィールドを持たせます。例えば、`value` が配列の行や欠測フラグを持つ行を用意し、独自損失で採点できます。予測は `row.input` を受け、損失は行全体を受けます。独自型に `weight` があれば自動で適用されます。独自の倍率をさらに持つなら、行全体の重みと混同しない名前にします。

| 入口 | 必要な関数 | 適した題材 |
|---|---|---|
| `S::make_observation_model(rows, predict, loss, prior)` | `predict(input, state)`、`loss(state, row, predicted)`、`prior(state)` | 独立した観測の合計。末尾2個は省略可 |
| `S::make_context_model(rows, context, predict, loss, prior)` | `predict(context, input, state)`、`prior(context, state)`。損失は同じ3引数 | 地図など複数行が共有する既知データをモデルで所有する |
| 独自の `model(state)` | 制約と事前項を含む総評価値を返す | 時系列、複数行にまたがる条件、特殊なシミュレーション |
| 独自モデルの `candidate(current, next, current_energy)` | 候補の総評価値を返す。全体評価に追加する任意の機能 | 更新した箇所に関係する項だけ再計算できる |

`rows` は値渡しです。共有データを自分で保持させる場合は `make_context_model` を選びます。末尾の損失は `Gaussian{}`、事前項は0が既定です。事前項だけ加えるときは第3引数に `S::Gaussian{}`、第4引数に `prior` を明示します。Context付きの場合はこの二つが第4、第5引数です。

$$E(s)=\mathrm{prior}(s)+\sum_ {i=1}^{N}w_ {i}\ell_ {i}(s)$$

- `prior` は全体の採点で一度だけ、`loss` は重みが正の各行で呼びます。`loss` は重みを付ける前の値を返します。重みは非負かつ有限です。0の行は残りますが、予測と損失を省略します。
- 入力、候補、評価条件を固定したときに同じ採点になるようにします。候補を禁止する場合は正の無限大を返せます。その時点で以降の行の評価を打ち切ります。NaNや負の無限大は使いません。
- 例として事前項が5、行の損失が6、1、重みが0.5、3なら、合計は11です。`loss` でも重みを掛けると15.5になります。

| 操作 | 戻り値と用途 |
|---|---|
| `model(state)` | 総評価値。Sessionへ移す前に手計算との照合に使える。内部のキャッシュを更新し得るため非const |
| `model.size()` | 重み0も含む登録行数 |
| `model.observations()` | 行への読み取り専用の `std::span`。行の追加、置換、削除の前に使い切る |
| `model.prediction(input, state)` | 予測関数の生の戻り値。配列や独自型も可 |
| `model.mean_prediction(input, state)` | 損失が `mean` を提供するときの変換後の値。単一の状態に対する予測 |
| `model.context()` | 所有する共有データへの参照。Sessionでの編集は `update_model` 内で行う |
| `Model::observation_type` | 観測一行の型。共通処理で観測ベクトルを宣言したいときに使う |

Sessionからは `fit.model()` で読み取り専用の参照を得ます。予測を取り出すには、読み取り専用のモデルからも呼び出せる予測関数を用意します。独自損失が単なるラムダなら通常は `mean` がありません。予測が既に欲しい単位なら `prediction` を使います。

型を指定して構築する場合は `S::ObservationModel<Row, Predict, Loss, Prior, Context>` を使います。`Context` 型は省略できます。コンストラクタの引数順は `rows, predict, loss, prior, context` です。Context付きのファクトリ関数は `context` を第2引数に取るので、直接構築するコードでは順番を確認します。

### A03. 標準損失と直接計算　何をそのまま渡せるか

| 損失 | 行の観測値 | `predict` で返すもの | `mean_prediction` の単位 |
|---|---|---|---|
| `Gaussian{}` | 連続値 | 平均 | そのまま |
| `Huber{h}` | 連続値 | 中心 | そのまま |
| `BernoulliLogit{}` | 成功1、失敗0 | 有限なロジット | 成功確率 |
| `PoissonLogMean{}` | 0以上の整数件数 | 平均件数の有限な自然対数 | 平均件数 |

この表の損失の型はいずれも `S::` の下にあります。損失オブジェクトを `loss(state, row, predicted)` と直接呼ぶと、その一行の重みを掛ける前の値が返ります。静的な `mean(predicted)` も単独で使えます。

| 採点 | 候補で変わる部分と単位 | 注意 |
|---|---|---|
| `Gaussian` | $z=\lvert y-\mu\rvert/\sigma$ に対し $z^2/2+\log\sigma$ | 尺度は標準偏差。候補ごとに変わる場合も対数項を残す |
| `Huber` | $z\le h$ なら正規と同じ。大きければ $h(z-h/2)+\log\sigma$ | `threshold` の既定は1.345。正で有限な固定値 |
| `BernoulliLogit` | ロジット $t$ を $p=1/(1+\exp(-t))$ に対応付け、成功は $-\log p$、失敗は $-\log(1-p)$ | 採点にはロジットをそのまま渡す。確率が既知なら下の直接関数 |
| `PoissonLogMean` | 対数平均 $u$、件数 $k$ で $\exp(u)-ku$ | $u$ は単位時間の対数発生率に観測時間の対数を足した値。0時間は別処理 |

すべて `S::` の静的関数で、戻り値は `double` です。第1引数が採点する値です。`prior` ではその位置に推定中の係数を、測定の採点では観測値を入れます。

| 呼び出し | 第2引数以降 | 境界での扱い |
|---|---|---|
| `gaussian_loss(value, center, sigma = 1)` | 中心、標準偏差 | 標準偏差は正で有限。尺度の対数も含む |
| `huber_loss(value, center, scale = 1, threshold = 1.345)` | 中心、尺度、切替値 | 尺度と切替値は正で有限 |
| `bernoulli_loss(value, p)` | 1になる確率そのもの | 0または1も許容。起きない結果は正の無限大 |
| `poisson_loss(count, mean)` | 0以上で有限な平均件数そのもの | 平均0なら0件のときだけ0。それ以外は正の無限大 |

正規分布に従うと考える係数 $a$ の中心が2、標準偏差が0.5なら、`S::gaussian_loss(s.real[a], 2.0, 0.5)` を事前項に使えます。複数の独立な情報は足します。関係する二変数に相関があるなら、同じ情報を二重に数えないよう同時分布を使います。

装置Aが80%、Bが20%で、IDがそれぞれ0、1なら、`S::bernoulli_loss(s.discrete[type], 0.2)` で表せます。Aの方が有利な分は $-\log 0.2+\log 0.8=\log 4$ です。3種類以上ならIDに対応する確率の負の対数を返し、確率0の種類を禁止します。

未知の個数 $k$ に平均3のポアソン事前分布を置くなら `S::poisson_loss(s.discrete[k], 3.0)` です。候補により個数が変わると、 $\log(k!)$ も変わるため、この関数は階乗項を含めます。観測用の `PoissonLogMean` と数値を比較する場合はこの項を調整します。

**取り出す単位**　`prediction` は予測関数の戻り値です。`mean_prediction` は一つの状態に対して損失の `mean` を適用します。複数状態にわたる平均はA08で集計します。シグモイドや指数関数のような非線形変換は通常、標本ごとに済ませてから平均します。

### A04. make_numeric_session と make_session　構築して保持する

| 入口 | 用意するもの |
|---|---|
| `S::make_numeric_session(p, model, param, move_param, chains)` | 数値パラメータとモデル。後ろ三つは省略でき、既定は標準設定と1鎖 |
| `S::make_session(initial, model, move, param)` | 状態のベクトル、モデル、提案。`param` は省略可 |
| `S::Session<Model, Move>(initial, model, move, param)` | 型を明示して構築する場合。通常は上のファクトリが型を推論する |

`S::Param` は乱数種と実行全体の設定、`S::MoveParam` は標準数値提案の設定です。位置を入れ替えないようにしてください。`chains` は1以上で、`make_numeric_session` は同じ初期値を複製します。異なる開始点は `restart` または `make_session` で指定します。

構築と `restart` では開始状態を登録します。評価は最初の実行時です。`using Fit = decltype(fit);` と書けば、そのSessionの結果型を `Fit::Result`、集計器を `Fit::Moments<double>` のように参照できます。

- 既定の数値状態と候補生成を使えるなら `make_numeric_session` から始めます。引数 `p` は読み取り専用参照、`chains` は `std::size_t` です。モデルと設定は値で渡します。
- 状態や提案を自作する場合、`initial` は空でない状態列です。その長さが鎖数です。`model` と `move` はセッション側が値で所有します。参照キャプチャしたデータの寿命は利用側で守ります。
- 数値変数の範囲設定は `Parameters`、実行設定は `Param`、標準提案の設定は `MoveParam` です。後二つは構築する前に決めます。`std::move(rows)` で渡した列は以後モデル側で読みます。

### A05. solve・solve_view・best　結果、寿命、停止理由

| 呼び出し | 戻り値 | 何が残るか |
|---|---|---|
| `fit.solve(budget)` | `Fit::Result` | 最良状態をコピーした `state`、`energy`、`report`、`revision` |
| `fit.solve_view(budget)` | `S::Report` | 実行状況。最良状態は直後に `fit.best()` で読む |
| `fit.best()` | `S::Best` | `const State* state` と `energy`。計算は進めない |
| `fit.sample(budget, project)` | `Fit::SampleResult<Value>` | 今回の `summary`、`report`、`revision`、`warmup_remaining` |
| `fit.sample_each(budget, emit)` | `S::Report` | 各標本を関数へ渡す。保存や集計は呼び出し側 |
| `fit.model()` | `const Model&` | 保持しているモデルの読み取り専用参照 |
| `fit.revision()` | `std::uint64_t` | モデルや初期状態の更新を識別する番号 |
| `fit.warmup_remaining()` | `std::uint64_t` | 採取前に残る準備の遷移数 |

`Result::state` は `std::optional<State>` です。空のときは `energy` が正の無限大です。`Best::state` は空なら `nullptr` です。`Best` 自体をコピーしてもポインタの寿命は延びません。次の実行や変更を越えて必要な値は自分でコピーします。`solve_view` が省くのは最終結果へ渡す状態コピーで、探索中の候補生成には状態コピーがあります。

**候補の有無と同期の状態**

同期とは、保持している候補の評価を現在の観測と条件にそろえる処理です。最良候補があること、同期が完了したこと、標本が十分なことは個別に確認します。

| `synchronized` | `has_estimate` | その時点でできること |
|---|---|---|
| false | false | 同期途中で現行の有限候補がない。予算を追加するか、問題側で決めた代替行動を取る |
| false | true | 現行の暫定解を利用できる。同期が残っているので、次回は同じ条件で続行する |
| true | false | 保持候補が全て禁止状態。`Stop::NoFiniteState`。制約と開始点を確認する |
| true | true | 現行条件の最良候補を読める。採取なら別に標本数を確認する |

`Stop::NoFiniteState` は保持候補についての結果です。状態空間のどこにも解がないという証明にはなりません。有限の初期値を少なくとも一つ用意し、`restart` でやり直せます。一部の鎖だけが無効なら、同期後に評価済みの有限な最良状態を使って無効な鎖を再開します。

**Report の全項目**

| 項目 | 意味 |
|---|---|
| `stop` | `Stop::Budget` または `Stop::NoFiniteState`。予定の回数を使い切る場合も前者 |
| `steps` | 完了した遷移数。棄却を含み、初期評価と再同期は含まない |
| `accepted` | 受理して状態を更新した遷移数 |
| `evaluations` | 完了した評価の回数。同期の評価を含み、提案段階で棄却した候補は含まない |
| `terms` | 観測モデルでは処理した事前項と行の数。重み0の走査も含む。独自の全体評価や候補差分は呼び出し一回が1項 |
| `emitted` | 呼び出し中に出力した標本数。準備中の遷移は含まない |
| `elapsed_us` | 実行に要したマイクロ秒。厳密な打ち切り時刻の保証はない |
| `synchronized` | 現行評価への同期が完了したか |
| `has_estimate` | 現行条件で有限の最良候補があるか |

カウンタは一回の呼び出しごとです。`sample` が準備と採取の両方を行えば、`steps` には両方が入ります。前の呼び出しで評価を途中まで行った分の `terms` は、前の呼び出しに計上されています。`accepted / steps` を計算するには、0件を避けて実数へ変換します。受理率が高くても移動幅が小さすぎれば広い範囲は調べられません。

結果の確認には `std::cerr << r << '\n';` を使えます。対象は `McmcState`、`Result`、`Best`、`Report`、`SampleResult`、`Moments` です。標準の状態や集計の配列は先頭20要素までを表示し、空の値は `none` と表示します。独自型を出力できない場合も、状態の表示を省いて他の情報を読めます。

`steps`、`accepted`、`evaluations`、`terms`、`emitted` と、結果に付く `revision` は64ビット符号なし整数で、`elapsed_us` は64ビット符号付き整数です。表示する場合は `std::cerr` を使い、提出用の標準出力を分けます。

### A06. Budget と Param　回数・時間・冷却・標本間隔

| 指定 | 意味 | 適した場面 |
|---|---|---|
| `S::Budget::for_steps(n)` | 完了遷移数の上限。初期評価は数えない | 実装や設定を同じ試行数で確認 |
| `S::Budget::for_us(us)` | 作成時刻から非負のマイクロ秒数 | 今回の呼び出しごとに残り時間を割り当てる |
| `S::Budget::until(end, steps)` | `S::Clock` の絶対期限と任意の遷移数上限 | 複数処理で同じ終了時刻を共有する |
| `budget.time_left()` | 期限まで時間が残るか | 遷移数と独立に調べたい場合 |
| `budget.available()` | 時間があり、かつ `remaining_steps` が0でないか | 新しい処理を始められるか確認する場合 |

`Clock` は `std::chrono::steady_clock` です。`deadline` の上限値は時間制限を設けない指定です。`remaining_steps` は残りの完了遷移数です。どちらの上限もない既定構築の予算で長時間の実行を始めないよう、上のいずれかで上限を決めます。

上位Sessionは値渡しです。`for_steps(1000)` が作った同じオブジェクトを二回渡すとそれぞれ最大1,000遷移です。`for_us` で作ったオブジェクトの時刻はコピーされても変わらないので、二回目に新たな相対時間が付くことはありません。下位APIは `Budget&` を使い、完了すると呼び出し元の遷移予算も減ります。

`for_us` の引数は `std::int64_t`、`for_steps` と `until` の遷移上限は `std::uint64_t` です。`until` の第1引数は `S::Clock::time_point`、第2引数の既定は `UINT64_MAX` です。`for_steps(0)` で初回評価を開始することはできません。

**Param の既定値**

| メンバ | 既定値 | 使いどころ |
|---|---|---|
| `seed` | 1 | 乱数の開始値。同じ条件の比較には同じ値を使う |
| `sample_stride` | 1 | 採取中に鎖ごとに標本を出す遷移間隔。1以上 |
| `start_temperature` | 1 | 探索の開始温度。正で有限 |
| `end_temperature` | 0.001 | 探索の終了温度。正で有限 |
| `cooling_steps` | 0 | 冷却の総遷移予定。分割する場合は全体の予定を入れる |
| `cooling_deadline` | `Clock::time_point::max()` | 冷却終了の時刻。明示すれば遷移数による予定より優先 |
| `observation_check_interval` | 32 | 観測評価中に時計を確認する項数。1以上 |
| `warmup_steps` | `std::nullopt` | 全鎖合計の準備量。未指定と明示的な0は意味が異なる |

**例**　合計30,000遷移を前半10,000、後半20,000に分けるときは、`cooling_steps` に30,000を指定できます。冷却終了時刻も冷却用の総遷移数も明示しないとき、実行可能な最初の探索予算から冷却予定が決まります。期限と遷移の両方を持つ予算では、予定の計算で時刻が優先されます。冷却が終了しても、実行予算が残れば終了温度で探索を続けます。

### A07. 観測や既知情報の変更　いつ何を無効にするか

| 状況 | 操作 | 既存の計算の扱い |
|---|---|---|
| 同一条件で時間を追加 | 実行メソッドをもう一度呼ぶ | 鎖と乱数を継続。同一段階なら途中の計算も再開 |
| 新着の観測だけ受信 | `fit.add_observations(batch)` | 新しい行を登録。同期済みで条件を満たせば、保持した評価に追加分を足す。空なら何もしない |
| 訂正、新しい観測集合 | `fit.replace_observations(rows)` | 置換後の全行を渡し、全候補の再評価を予約 |
| 古い情報を取り除く | `fit.retain_last(n)` | 末尾の最大n行を残す。削除が発生したら全再評価。0で全行を削除 |
| 地図、参照先、事前項を変更 | `fit.update_model(edit)` | `edit(model)` で編集し、評価を無効にする。次の実行で全再評価 |
| 開始値や鎖数を変更 | `fit.restart(states)` | 初期状態、乱数、探索履歴、準備残量を初期化。モデルと提案オブジェクトは保持 |
| 状態の次元、値域、カテゴリの意味、モデルの型を変更 | 新しくSessionを構築 | 設定や提案も含めて構築し直す |

`add_observations`、`replace_observations`、`retain_last` は観測列を持つ標準の観測モデルで使います。独自の全体評価が自分で行を持つ場合、その内容は `update_model` に渡す関数の中で編集できます。外部の参照先を変更した場合も、例えば `fit.update_model([](auto&) {});` として評価の無効化を通知します。同じ測定を何度も追加しないよう、更新と計算再開を分けます。

`restart` は標準提案で学習した移動幅を保持します。提案の学習結果も初期化して全く同じ条件を再現したい場合は、同じパラメータで新しいSessionを構築します。

**観測時点を保存する例**　地図の距離が最初から誤っていたなら、共有地図を訂正し全ての観測に適用します。工事で今の時刻から距離が変わったなら、古い測定が参照すべき距離や不変な環境IDを行に保存します。同じ係数を推定し続けても、入力の意味は測定時点に合わせます。

更新を行う5メソッドの戻り値は `void` です。観測と初期状態はベクトルを値で、`retain_last` は `std::size_t` を受け取ります。`update_model` のコールバックは編集可能なモデルへの参照を受け取ります。変更を登録したら同じ更新を再送せず、そのまま実行を続けます。

**更新後の評価順**

1. 更新の登録で `revision` が変わり、前の評価条件での最良状態は `best()` から見えなくなります。更新メソッドの中では探索しません。
2. 次の実行予算で、以前の最良状態があれば優先して再評価します。現在の鎖の一つにその状態が残っていると分かるときは、評価を共有します。点数が等しいだけの別状態は別に計算します。
3. 残りの鎖を現在の条件で評価します。途中で予算が尽きても、現行条件で有限と判定できた候補は返せます。
4. 同期が完了してから新しい候補へ遷移します。全てが無効なら `NoFiniteState` で止まります。

**観測を追加した時点での再利用**　標準の観測モデルで、中身のある `batch` を加える場合は、直前の状態で扱いが分かれます。

| 追加直前の状態 | 次に計算する範囲 |
|---|---|
| 同期済みで有限候補がある | 保持した評価を基に追加分だけを評価する |
| 同期中でまだ有限候補が確定していない | 進んでいる部分和を保ち、新しい末尾まで延長する |
| 同期中ですでに有限候補がある、または同期済みで有限候補がない | 新しい条件で全体を再評価する |

追加時に省けるのは、保持候補の既存部分の計算です。追加のたびに新しい提案の全評価まで一定時間になるわけではありません。大量の行があるときは、A13の費用を確認してください。

### A08. sample・sample_each・Moments　平均、分散、分割集計

| 選択 | 渡すもの | 得られるもの |
|---|---|---|
| `fit.sample(budget, project)` | `project(const State&)` が各標本で集計したい値を返す | `Fit::SampleResult<Value>` に今回の集計、`report`、`revision`、`warmup_remaining` |
| `fit.sample_each(budget, emit)` | `emit(const State&, double energy, int chain)` | 戻り値は `S::Report`。分位点、行動別の点数、複数回の集計は外に保持 |

`sample` と `sample_each` は、必要な同期と準備を済ませてから標本を出します。先に `solve` を呼ぶ必要はありません。探索で実際に一度でも遷移が進むと、準備の必要量が再設定されます。準備のためだけに上位Sessionから呼ぶ `warmup()` はありません。

可動変数の数を $d$、鎖数を $C$ とします。準備量は全鎖の合計です。

| 条件 | 準備に使う遷移数 |
|---|---|
| 標準の数値提案で $d>0$ | $\max(512,64dC)$ |
| 標準の数値提案で全変数固定 | 0 |
| 独自提案 | `warmup_size(chains)` が利用可能ならその値。それ以外は $512C$ |
| `param.warmup_steps` を明示 | 指定値を優先。0を指定すれば省略 |

例えば、可動変数3個、4鎖の標準設定では768遷移を準備に使います。最初の予算500では標本0、残り準備268です。そのまま500遷移を足すと、間隔1なら通常232個の標本が得られます。途中でモデルを変更しなければ、呼び出しを分けても準備の進捗は残ります。

`sample_stride` は**各鎖で**何回の完了遷移につき一度記録するかです。例えば2鎖、間隔3、準備済みで採取を始めて4遷移だけ進むと、各鎖は2遷移なのでまだ0件です。次の2遷移で2件記録します。棄却も遷移に含めます。間引きは集計の費用を減らせますが、標本の独立性を保証しません。

`sample` は `project(state)` の戻り値を `Moments<Value>` に集計します。型は `double`、`std::array<double, K>`、長さ一定の `std::vector<double>`。整数のIDを直接返す代わりに、該当するかを表す実数や確率に変換します。

| 操作 | 結果 |
|---|---|
| `summary.count()` | 集計した件数 |
| `summary.mean()` | `const std::optional<Value>&`。0件で空。参照先の集計器の寿命に注意 |
| `summary.variance()` | `std::optional<Value>`。2件未満で空。各成分の偏差平方和を件数−1で割る |
| `moments.add(value)` | 同じ次元の有限値を一つ追加し、平均と偏差平方和を更新 |

ここで計算する分散は標本間のばらつきです。平均値の推定誤差や有効標本数、成分間の共分散は自動計算しません。予測の標準偏差が欲しければ分散の平方根を取ります。

これまでの観測全体を $D$ とします。次の測定値 $Y$ の予測分散には、状態を決めた後にも残るノイズがあります。状態別の予測平均を $m(\theta)$、測定分散を $v(\theta)$ とすると、次の二つを足します。

$$\mathrm{Var}(Y\mid D)=\mathrm{Var}(m(\theta)\mid D)+\mathrm{E}(v(\theta)\mid D)$$

同じ尺度の正規測定なら後半はその尺度の二乗です。成否なら状態ごとの成功確率を $p$ として $p(1-p)$、ポアソン件数なら平均件数自体が状態別の分散になります。

`sample_each(budget, emit)` は `emit(const State& state, double energy, int chain)` を呼びます。`chain` は0始まりです。コールバックを呼び出し後まで保持しないので、呼び出し側の集計器を参照で取り込めます。渡された状態の参照はその場で使い、後で使うなら値をコピーします。

- 標本の分位点、中央値、同時に成り立つ事象の確率、鎖別の傾向を調べるときに便利です。
- 呼び出しごとに `sample` の集計は新しくなります。合算したいときは外の集計器を使います。標本数の異なる区間の平均を単純平均すると重みが変わります。
- `revision()` が変わったら外部集計を分けます。行動のリストや予測先など、目的関数以外の集計条件を変えた場合にも分けます。
- 標本列を保持する場合は必要な成分だけコピーすると、出力コールバックに使う時間とメモリを抑えられます。

### A09. Domain・NumericMove・MoveParam　提案幅と複数鎖

| 宣言 | 指定の順序と意味 |
|---|---|
| `S::Domain::Real` | `lower, upper, scale` を `double` で指定。直接構築する場合、幅は正で有限。`Parameters::real` の自動設定は使われない |
| `S::Domain::Discrete` | `lower, upper` が `std::int64_t`、`categorical` は既定でfalse。trueならカテゴリ |
| `S::Domain` | `real` と `discrete` のベクトル。状態と成分数、順序を合わせる |
| `S::make_numeric_move(domain, options)` | `S::NumericMove` を返す。`options` は省略可能な `S::MoveParam` |
| `S::NumericMove(domain, options)` | 直接構築も可能。`domain` は値渡し。固定座標を除いて提案を作る |

| `MoveParam` | 既定 | 対象 |
|---|---|---|
| `adapt` | true | 探索と準備で実数・整数の変更幅を調整 |
| `difference_probability` | 0 | 準備と採取で、他の二鎖の差に沿う提案の確率 |
| `cauchy` | true | 探索で大きな移動も出やすい分布を使う |
| `stretch_probability` | 0.3 | 準備と採取で、別の鎖を中心に実数座標を伸縮する確率 |

伸縮は可動実数と2鎖以上、差分方向の提案は可動実数と3鎖以上で有効です。二つの確率は非負、合計1以下です。集団提案で変更するのは実数部分だけです。整数・カテゴリがある場合は単一座標の変更も選べるようにします。採取中は幅の適応を止めます。

`NumericMove` を直接呼ぶときは `next` に現状態をコピーしてから `move(current, next, rng, ctx)` を実行します。戻り値は対数提案比で、負の無限大なら評価せず棄却します。完了した試行につき `feedback(accepted, ctx)` を一度渡します。セッションまたは `run` 経由なら推定器がこれを行います。

**複数の峰を見分ける**

`make_numeric_session(p, model, param, move, 4)` は同一の初期値から4鎖を動かします。候補領域を広く試すなら、`p.initial()` を4個コピーし、実行可能な異なる値にして `fit.restart(std::move(starts))` に渡します。

1. まず、状態の符号やラベルを入れ替えると同じ予測になる問題か調べます。重要なのが予測なら、その予測が安定しているかを比較します。
2. 異なる開始点で `sample_each` の `chain` ごとに観測したい量を集計します。開始点に依存して結果が分かれたままなら要注意です。
3. 準備量、移動幅、総予算を点検します。4鎖で総遷移数を据え置くと、一鎖当たりの計算はおよそ4分の1になります。既定の準備量も鎖数に依存します。
4. 乱数種や予算を変え、目的とする確率や行動の安定性を調べます。集団提案を使う鎖は互いに影響するため、単純に独立な標本と扱いません。

離れた峰へ一鎖ずつ置けば、各峰の確率が等しいと分かるわけではありません。峰の間を移動できないまま等数の標本を混ぜると、初期の鎖の配分を反映してしまうことがあります。

### A10. 独自状態・symmetric_move・hastings_move・Rng

合計1の割合を独立に三つ動かすと、合計が1になることはほぼありません。二つを選び、一方に足した量をもう一方から引くと合計が保たれます。順列なら二要素の交換で各IDが一回ずつ現れる条件を保てます。

独自型には `McmcEstimator<MyState>` を使います。状態はコピー、代入、交換ができ、実行中に形や次元を変えないことが前提です。初期候補は空でない `std::vector<MyState>` にまとめます。状態の内部で可変データを共有するときは、候補への書き込みで現在の状態まで変わらないようにします。

提案の呼び出しは `move(current, next, rng, ctx)` です。`current` は読み取り専用、`next` は直前に現在状態をコピーした書き込み先です。`ctx.population` は全鎖の状態を読むためのビューです。提案は `next` だけを編集します。

| 使い方 | 関数が返すもの | 次の処理 |
|---|---|---|
| `S::symmetric_move(fn)` | `bool` | trueなら提案比1で評価。falseなら評価を省いて棄却 |
| `S::hastings_move(fn)` | 逆方向と順方向の提案確率の比の自然対数 | 有限なら受理式へ加える。負の無限大なら評価を省いて棄却 |
| ラップせず独自提案を渡す | 同じ対数提案比 | 探索に使用可能。上位で標本採取を利用するには型が `sampling_safe` を真と明示している必要がある |

`symmetric_move` は対称性を自動で検証しません。左右へ等確率で動き、範囲から外れた場合に元の状態へ留まるのと、範囲内の行き先が出るまで繰り返し引くのとでは提案の確率が変わります。不均一な場合は、実際の候補生成手順から比を求めます。

`feedback(accepted, ctx)` を持つ提案は完了した試行の後に通知を受けられます。`Sample` で集める間は提案分布を学習によって変えないようにします。独自に採取へ対応させるときは、提案比、状態の到達可能性、周期性も確認します。

| `MoveContext` の欄 | 読み取れる情報 |
|---|---|
| `phase` | `Phase::Search`、`Phase::Warmup`、`Phase::Sample` |
| `temperature` | 試行の温度。準備と採取では1 |
| `chain` | 今回動かす鎖の0始まりの添字 |
| `population` | `std::span<const State>`。鎖の集団。他の鎖を参照した提案に使える |
| `revision` | 現在の更新番号。問題依存の補助情報を更新する判断材料 |

乱数は `S::Rng&` から受け取ります。独立に組み立てるなら `S::Rng(seed)` で初期化できます。

| 操作 | 値域・用途 |
|---|---|
| `next()` | SplitMix64による64ビット符号なし整数 |
| `uniform()` | 0以上1未満の一様乱数 |
| `log_uniform()` | 0より大きく1以下の一様乱数の自然対数 |
| `integer(n)` | 0以上n未満の一様整数。nは正の `int` |
| `normal()` | 平均0、分散1の標準正規乱数 |

`Rng` の既定seedは1です。`next` は `std::uint64_t`、`integer` は `int`、残る三つは `double` を返します。`MoveContext::chain` は `std::size_t`、`emit` の鎖番号は `int` です。

**受理の規則**　現在を $s$、次の候補を $s'$、温度を $T$ とします。 `hastings_move` で返す対数比は $H=\log q(s\mid s')-\log q(s'\mid s)$ です。対称なら $H=0$ です。0より大きく1以下の一様乱数を $U$ とすると、判定は次の式です。

$$\log U\leq(E(s)-E(s'))/T+H$$

無効な提案は `symmetric_move` ならfalse、`hastings_move` なら負の無限大を返します。対数比へNaNや正の無限大は渡しません。鎖の現在位置と最良候補は別に記録され、評価まで進んだ候補は棄却されても最良になる場合があります。

### A11. 全体評価・candidate・append_energy　総点と増分

| 変更されるもの | 入口 | 関数が返す値 |
|---|---|---|
| 候補全体を初めて見る | `model(state)` | その状態の総点。事前項・禁止条件も合わせる |
| 変わるのは状態 | `candidate(current, next, current_energy)` | 次の状態の総点。全計算に戻れる実装にする |
| 変わるのは目的関数 | `engine.append_energy(delta, budget)` | `delta(state)` で同じ状態に加える分だけ |
| 変わるのは観測数 | `fit.add_observations(batch)` | 新着行を渡す。利用側で保持候補の総点を操作しない |

評価関数を関数オブジェクトで実装し、通常の `operator()(state)` に加えて `candidate(current, next, current_energy)` を用意できます。新旧二状態で変化した項の集合を $A$ とすると、例えば次の計算が使えます。

$$E(s')=E(s)+\sum_ {i\in A}\bigl(e_ {i}(s')-e_ {i}(s)\bigr)$$

**戻り値は右辺全体です。** 観測に限らず、変化する事前項や制約も含めます。二つの変更から同じ項が影響を受けるなら一度だけ扱います。複数座標の変更や集団提案のときは全評価へ戻す実装から始めると確認しやすくなります。

`candidate` は採用が決まる前に呼ばれます。現在の状態に紐づくキャッシュを候補に合わせて上書きすると、棄却された後に整合性が失われます。最初に全計算との差を小さなデータで調べてください。差の加算を続けると浮動小数点の丸め誤差も蓄積し得ます。

### A12. reset・run・observe・refresh　実行段階を手動で管理する

普段の呼び出し順を変えたいときは `S engine(param);` を構築し、モデル、提案、予算を呼び出し側で保持します。実行メソッドには変更可能な `Budget&` を渡します。`best()` を除く下表の返り値は `Report` です。

| 操作 | 責務 |
|---|---|
| `engine.reset(initial, model, budget)` | 空でない初期状態列をコピーし、履歴と乱数を初期化して評価する。`initial` は `std::span<const State>` として渡せる列 |
| `engine.run(phase, model, move, budget, emit)` | 指定段階を実行する。`emit` は省略可。採取結果を利用する場合は渡す |
| `engine.best()` | 現行の `Best` を読む。次の実行・更新前まで有効 |
| `engine.observe(model, batch, budget)` | 観測モデルへ行を追加し同期する。空の追加で履歴を捨てない |
| `engine.replace_observations(model, rows, budget)` | 行全体を入れ替えて再評価する |
| `engine.refresh(model, budget)` | 共有データや事前項の変更を反映するため全再評価する |
| `engine.append_energy(delta, budget)` | 同期済みで有限候補がある場合に、目的関数へ足す増分を登録・評価する |

`append_energy` の `delta(state)` は、同じ状態について変更後から変更前の評価値を引いた**増分だけ**を返します。以後の全評価関数にも追加分を必ず反映します。追加が中断されたら、更新済みの全体評価を使って `run` を再開します。`delta` をもう一度登録しません。

**下位APIの呼び出し順**

1. モデル、提案、開始状態の列を用意し、最初に一度 `reset` します。初期評価で時間が尽きたら同じモデルで `run` を続けます。
2. 一組の解を探すときは `run` の段階に `S::Phase::Search` を指定し、`best()` から状態を読みます。標本が必要なら `S::Phase::Warmup` を経て、`S::Phase::Sample` と出力関数を指定します。
3. 同じ条件で続けるときは、次の予算を用意し、同じ段階の `run` を呼びます。`reset` すると鎖も乱数も初期化されます。
4. 条件を変えるときは対象に応じて `observe`、`replace_observations`、`refresh`、`append_energy` のいずれかで一度だけ通知します。変更前の集計は分け、新しい条件で必要な準備を行います。

下位APIにはSessionの自動準備がありません。必要な `Warmup` と `Sample` を明示し、段階をまたぐ予算配分、モデルの整合性、参照の寿命、採取の正しさを管理します。

`S::Phase::Search` は指定温度で最良候補を探索、`Warmup` は温度1で標本を出さずに準備、`Sample` は温度1で採取します。`model` と `move` は同じものを次の実行へ渡します。`emit` はA08と同じ3引数です。`observe` と `replace_observations` が受け取るのは編集可能な観測モデル、観測行のベクトル、参照渡しの予算です。

### A13. 計算量と期限　処理が途中で止まった場合

観測数を $N$、状態のコピーに要する要素数を $d$、鎖数を $C$、一行の走査・予測・採点の費用を $P$、完了遷移数を $M$、集計する成分数を $K$ とします。行の費用が同程度で事前項が軽い場合の目安です。

| 処理 | 費用の目安 | 判断のポイント |
|---|---|---|
| 未知変数の宣言 | 一つにつき償却 $O(1)$ | 固定の変数も添字を持つ |
| 初期状態の準備 | $O(C(d+1))$ | 数値状態を複製する。初回評価は実行時 |
| 一候補の通常評価 | $O(1+NP)$ | 重み0では走査だけ残る。禁止が確定すれば後続は不要 |
| 保持状態の全再評価 | 最大 $O((C+1)(1+NP))$ | 最良候補と同一の鎖は再評価を共有できる |
| 末尾への $\Delta N$ 件追加後の同期 | 再利用時は $O((C+1)\Delta N P)$ | 行登録やベクトル再確保の費用は別。以降の各候補は通常全件を見る |
| 探索・準備・採取 | 通常 $O(M(1+d+NP))$ | 同期や集計を別に加算。差分評価を使っても候補コピーが残る |
| 一標本の集計 | 射影の計算に加えて $O(K)$ | 平均と分散だけなら保持量も $O(K)$ |
| 主な状態領域 | $O(C(d+1))$ | 加えてモデル、観測列、提案、出力領域が必要 |

例えば一行評価が主な費用なら、1,000行で10,000候補は約1,000万行分の評価です。毎ターンの観測が増えると、同じ時間で評価できる候補が減ります。`terms` と `evaluations` の両方を見ると、候補当たりの処理量の変化を追えます。

標準観測モデルのGaussianとHuberは、各行に最後に使用した尺度とその対数を保持します。評価した最大行数に対して一行当たり `double` 2個が目安で、ベクトルの余剰容量は別です。尺度が変わったら対数を求め直します。直接呼び出す損失オブジェクトには、この行別の保存領域はありません。

**期限を超えやすい場合**

- 標準の観測モデルは一定の項数ごとに時計を見ます。事前項が先頭の1項です。途中までの合計、次に読む位置、提案した状態、温度、判定用の乱数を保持し、同じ段階を再開するときに使います。
- 独自の全体評価、`candidate`、状態のコピー、一回の予測やコールバックの途中は強制停止できません。初回の評価、行の登録、出力、評価後の集計にも時間を見込みます。
- 採取すべき遷移が完了しても出力する時点で時間が切れていたら、1件を保留します。同じ採取段階の再開時に時間があれば先に渡します。この場合は `for_steps(0)` でも保留出力を受け取れることがあります。
- モデルが変われば、以前の条件の途中の提案、保留出力、冷却の予定を破棄します。別の実行段階を実際に開始した場合も、中断中の試行や保留出力を持ち越しません。
- 準備中に予算が尽きた場合は同じSessionで採取を続けます。データ変更や探索の遷移がなければ、残りの準備から進みます。

### A14. 出力の選び方　何の誤差や費用を最小化するか

| 採点 | 出力の候補 | 注意 |
|---|---|---|
| 状態そのものの評価値が小さいほどよい | `solve` で得た合法な状態一組 | 全体最適の保証はない |
| 一点予測の二乗誤差 | 予測の平均 | 変換があれば標本ごとに変換を済ませる |
| 一点予測の絶対誤差 | 予測の中央値 | `sample_each` で値を保持して順序統計量を求める |
| 不足と余剰の費用が異なる | 単価から決まる分位点 | 出力制約があれば近くの合法な値を採点する |
| 正しい種類なら1点 | 標本で最も出現した種類 | 連続係数も未知なら、最良候補の種類と出現率最大の種類が異なり得る |
| 得点が操作・隠れ状態の両方に依存 | 各標本で全操作の得点を計算し平均得点最大の操作 | 費用なら最小を選ぶ。各標本で選んだ操作の多数決とは異なる |

| 指定 | 探索や標本への影響 |
|---|---|
| `p.real` などの初期値 | 計算を始める場所。短い実行では初期値の影響が残り得る |
| 変数の範囲 | 提案できる領域を制限する |
| 有限の事前項 | 観測の損失に加算され、全候補の比較に効く |
| 正の無限大の事前項 | 複数変数にまたがる禁止条件も表現できる |

標準偏差を正に保つため、 $u=\log\sigma$ とおく例を考えます。元の $\sigma$ で定義した関数の最小値を探すだけなら、 $\sigma=\exp(u)$ を代入して評価できます。

一方、 $\sigma$ の同じ幅に同じ事前確率を置きたいとき、 $u$ の同じ幅に対応する $\sigma$ の幅は、 $u$ が大きいほど広がります。変換後の密度には $\exp(u)$ が掛かるため、負の対数には $-u$ を足します。座標を変えると密度の最大点も変わり得ます。どの座標の密度を最大化したいか、どの分布から標本を得たいかを決めてください。

標本を確率として読むには、対象の密度または確率が $\exp(-E)$ に比例し、正規化できるように評価式を作ります。損失を定数倍すると最小点は変わらなくても標本の広がりは変わります。測定を平均した値を目的関数へ入れる場合、事前分布との比や同じ情報の二重計上に注意します。
