# McmcEstimator サンプルコード集

**コンテスト用 ｜ C++20 ｜ `mcmc_estimator_v17.hpp` ｜ 標準入力で試せる38本**

入力と測定結果があり、候補を決めると結果を予測できる問題に使います。未知の係数や種類を一組出したいなら `solve`、予測の平均や行動の期待損失まで求めたいなら `sample` または `sample_each` から選びます。

## 本番で最初に見る場所

| 今したいこと | 行き先 |
|---|---|
| 自分の式へ最短で書き換える | S00 のコード枠全体をコピー |
| 似た入出力や制約から探す | この下の「問題から引く」 |
| 引数順、既定値、戻り値、寿命を調べる | 「API名から引く」の A01〜A14 |
| 時間切れ、空の結果、不自然な値を調べる | F01 の症状別一覧 |
| 過去の行を保持して毎ターン答える | S33 の時間管理、S13 の観測更新 |
| 提出直前に確認する | F02 のチェックリスト |

**移動方法**　ページ内検索で、番号の末尾に半角ピリオド `.` を付けると、該当する本文の見出しに直接移動できます。例えばS17の後に半角ピリオドを付けて検索します。GitHubの見出し一覧でも、番号の後ろに題材名やAPI名が表示されます。

## 問題から引く

### 題材が違うときは、欲しい答えと観測の形で選ぶ

| 本番の部分問題 | コピー元 | 自分の問題に合わせて替える場所 |
|---|---|---|
| 経路を通るのにかかった時間から、区間別のコストを復元する | S27 | 品物の組を通過区間の列に、合計重量を所要時間にする。実数のコストなら `p.real` と `s.real` を使い、合計と損失の引数も `double` にする |
| いくつかの候補をまとめて調べ、「当たりを含むか」だけが届く | S26 | グループの作り方と誤答率を替える。全体の当たり数が固定なら一つずつ入れ替える提案を使える |
| 相手の強さを推定して次の対戦を選ぶ | S34 | 最後の一組の比較を各対戦候補に広げる。勝ったときの点が違えば標本ごとに点を掛けて平均する |
| 盤面に対する相手の行動確率を知りたい | S25 | 盤面から各手の評価値を作る。手数を替えるときは全候補の正規化も同時に替える |
| 最終結果しか分からないシミュレーションで、途中の処理を推定したい | S12 | 一回の測定で行った操作をまとめて入力に持たせ、候補ごとに同じ初期条件から再現する |
| 一度しか実行できない操作を、失敗時の費用まで含めて決めたい | S35 | 各状態での費用を自分の採点式に替える。得点なら平均が最大の操作を選ぶ |
| ターンごとに測定して答える。残り時間が毎回異なる | S33 | 入力受領時刻と期限の計算、時間切れでも合法な応答、出力形式を替える |

**選ぶ順番**　まず答えが一組の状態、予測値、行動のどれかを決めます。次に観測が数値、成否、件数、順位のどれかを確認し、最後に合計一定、個数固定などの制約を合わせます。少数の候補を全て評価できる場合は、列挙で検算できます。

### 係数・種類・誤差と周期

| 問題の特徴 | 例 | 主に使う機能 |
|---|---|---|
| 単価と基本料金を求め、次の請求額を予測 | S00 | `p.real`、`predict`、`solve` |
| 入力が複数あり、測定ごとに精度が違う | S01 | `Observation`、`weight`、`Gaussian` |
| 各倍率も切片も整数に限る | S02 | `integer`、`discrete` |
| どの式が使われたかも不明 | S03 | `category`、`discrete` |
| 増え方がだんだん緩やかになる | S04 | `real`、`predict` |
| 少数の極端な外れ値を含む | S05 | `Huber`、`scale` |
| 測定が少なく、係数の傾向が既知 | S06 | `prior`、`gaussian_loss` |
| 出荷比率と試験結果から種類を当てる | S06B | `category`、`prior`、`bernoulli_loss`、`sample` |
| 四係数と測定の標準偏差を同時に推定 | S07 | `gaussian_loss`、`loss` |
| 係数の推定後に測定の精度を見積もる | S08 | `prediction`、`model` |
| 正の尺度の最尤値と観測後の平均を求める | S30 | `prior`、`sample`、`gaussian_loss` |
| 時刻や角度が一周して元に戻る | S36 | `real`、`predict`、`prediction` |
| 途中の一日から生産量が変わった | S15 | `integer`、`real` |

### 成否・件数・選択・観測の上限

| 問題の特徴 | 例 | 主に使う機能 |
|---|---|---|
| 入力で成功確率が変わる。記録は1試行1行 | S09 | `BernoulliLogit`、`prediction`、`mean_prediction` |
| 入力ごとの成功数と試行数だけ分かる | S28 | `BernoulliLogit`、`mean`、`loss` |
| 対戦していない二人の勝率を予測 | S34 | `BernoulliLogit`、`prior`、`mean_prediction`、`sample` |
| 相手が三つの候補から一つ選ぶ | S25 | 独自のRow、`predict`、`loss` |
| 観測時間の異なる件数データ | S10 | `PoissonLogMean`、`mean_prediction` |
| 上限を超えると同じ表示になる | S24 | `gaussian_loss`、独自のloss |
| 連続値と0/1の記録から共通のずれを推定 | S32 | `gaussian_loss`、`bernoulli_loss`、`prediction` |

### 欠測・相関・シミュレーション

| 問題の特徴 | 例 | 主に使う機能 |
|---|---|---|
| 二軸に相関があり、一方が欠ける | S11 | 独自のRow、`loss`、`gaussian_loss` |
| 直前の誤差の一部が次に残る | S19 | `operator()`、`make_numeric_session` |
| 履歴から最終完了時刻だけを再現 | S12 | `Observation`、`predict` |
| 壁で反射する物体の未来位置を予測 | S18 | `initial`、`restart`、`solve_view`、`best` |

### 更新がある問題と対話形式

| 問題の特徴 | 例 | 主に使う機能 |
|---|---|---|
| 料金記録が毎日届く。訂正後は直近だけ使う | S13 | `add_observations`、`replace_observations`、`retain_last` |
| 全経路に共通する地図の誤りが判明 | S14 | `make_context_model`、`context`、`update_model` |
| 一件ごとに制限時間があり、必ず応答する | S33 | `add_observations`、`until`、`solve_view`、`best` |

### 制約・組合せ・部分観測からの復元

| 問題の特徴 | 例 | 主に使う機能 |
|---|---|---|
| 電圧差から端子電圧を復元 | S20 | `operator()`、`candidate` |
| 材料の割合は非負で全体の和が1 | S21 | `make_session`、`symmetric_move`、`Rng` |
| 矛盾した比較結果から順位を復元 | S22 | `make_session`、`symmetric_move` |
| 当たりが必ずK個。まとめて検査した結果がある | S26 | `symmetric_move`、`bernoulli_loss` |
| グループの合計重量から整数の内訳を復元 | S27 | `integer`、`gaussian_loss` |
| 誤差や故障を含む距離から目的地を当てる | S31 | `integer`、`weight`、独自のloss |
| 複数の探知器が反応した場所を絞る | S23 | `hastings_move`、`sample_each`、`Rng` |

### 不確かさを含む予測と行動選択

| 問題の特徴 | 例 | 主に使う機能 |
|---|---|---|
| 二つの入力で次の実測値の平均と分散を求める | S16 | `sample`、`mean`、`variance` |
| 不足と余りの単価が異なる発注量を選ぶ | S17 | `sample_each`、分位点 |
| 嘘を含む大小ヒントから次の質問を選ぶ | S29 | `integer`、`bernoulli_loss`、`sample_each` |
| 装置の種類が未知のまま、平均費用で操作を選ぶ | S35 | `prior`、`category`、`sample_each` |

## API名から引く

**表記**　`S` は `McmcEstimator<>`、`p` は `S::Parameters` の変数、`fit` は作成したセッション、`Fit` は `decltype(fit)` です。独自状態は `McmcEstimator<MyState>` を使います。コード中の `session` と `fit` は同じ役割です。

| 名前・検索語 | 仕様 | 関連する問題・参照先 |
|---|---|---|
| `McmcState`、`Parameters`、`real`、`integer`、`category`、`initial`、`domain` | A01 | S00、S02、S03、S18 |
| `Observation`、`ObservationModel`、`make_observation_model`、`make_context_model`、`weight`、`prior` | A02 | S01、S11、S14、S31 |
| `prediction`、`mean_prediction`、`size`、`observations`、`context` | A02 | S09、S14、S28、S32 |
| `Gaussian`、`Huber`、`BernoulliLogit`、`PoissonLogMean`、`mean` | A03 | S05、S09、S10、S28 |
| `gaussian_loss`、`huber_loss`、`bernoulli_loss`、`poisson_loss` | A03 | S06、S07、S23、S32 |
| `Session`、`make_numeric_session`、`make_session`、`model`、`revision` | A04 | S00、S18、S21、S26 |
| `solve`、`solve_view`、`best`、`Result`、`Best`、`Report`、`Stop`、`operator<<` | A05 | S00、S18、S33 |
| `Budget`、`Clock`、`for_us`、`for_steps`、`until`、`available`、`time_left`、`Param` | A06 | S33 |
| `add_observations`、`replace_observations`、`retain_last`、`update_model`、`restart` | A07 | S13、S14、S18 |
| `sample`、`sample_each`、`SampleResult`、`Moments`、`add`、`count`、`mean`、`variance`、`warmup_remaining` | A08 | S16、S17、S34、S35 |
| `MoveParam`、`Domain`、`NumericMove`、`make_numeric_move`、`chains` | A09 | S18、A09の設定表 |
| `symmetric_move`、`hastings_move`、`sampling_safe`、`MoveContext`、`feedback`、`Rng` | A10 | S21、S22、S23、S26 |
| `operator()`、`candidate`、`append_energy` の区別 | A11 | S19、S20、A11の区別表 |
| `reset`、`run`、`Phase`、`observe`、`replace_observations`、`refresh`、`append_energy` | A12 | A12の呼び出し順 |
| 処理量、実時間、途中再開、期限の超過 | A13 | S20、S33 |
| どの推定値を提出するか、事前分布、最小化・最大化 | A14 | S17、S30、S34、S35 |

## S00. 単価と基本料金を推定し、次の料金を予測する

**問題**　使用量を $x$、請求額を $y$ とします。請求額が $y=ax+b$ の周りに散らばるとき、単価と基本料金を推定し、別の使用量での料金を予測します。誤差の標準偏差は0.5とします。

**入力**　`N`、続くN行の `x y`、最後に予測する入力 `q` です。

**出力**　単価（傾き）、基本料金（切片）、予測額です。提出時は必要な項目だけ残します。

**コード**　`sample_00_v17.cpp`

```cpp
// 一入力から直線の係数と予測を出す
// 測定値が連続量なら、この例の predict と係数の宣言を交換して始める。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;  // 入力が複数なら double を配列や構造体に替える。

    // [入力] 既知の x、測定値 y、最後に予測したい x を読む。
    int n;
    if (!(std::cin >> n)) return 1;
    std::vector<Row> rows(n);
    for (auto& row : rows) {
        std::cin >> row.input >> row.value;
        row.scale = 0.5;  // 測定値の標準偏差。各行で違ってもよい。
    }
    double query;
    std::cin >> query;

    // [状態] 初期値、下限、上限。戻り値は係数を読むための添字。
    S::Parameters p;
    const auto a = p.real(0, -10, 10);
    const auto b = p.real(0, -10, 10);

    // [予測] 自分の問題に合わせ、候補から観測値を再現する式をここへ書く。
    auto predict = [a, b](double x, const McmcState& s) {
        return s.real[a] * x + s.real[b];
    };
    // [採点] 省略時は正規誤差。事前情報を使うなら第3、第4引数に損失と prior を渡す。
    auto model = S::make_observation_model(std::move(rows), predict);

    // [構築] ここからはモデルを fit が保持する。rows の内容は fit.model() から読む。
    auto fit = S::make_numeric_session(p, std::move(model));

    // [予算] 調整中は回数を固定。本番で時間を測るときは for_us または until を使う。
    const auto r = fit.solve(S::Budget::for_steps(30'000));
    if (!r.state) {
        // [出力] 例題の失敗表示。提出時は問題で許される値を出す。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }
    const auto& s = *r.state;
    const double y = fit.model().prediction(query, s);
    std::cout << std::setprecision(10) << s.real[a] << ' ' << s.real[b] << ' ' << y << '\n';
}
```

**入力例**

```text
4
0 1
1 3
2 5
3 7
4
```

**出力例**

```text
1.999873666 1.000251883 8.999746545
```

**確認**　入力が1増えるごとに表示が2増え、入力0で1なので、入力4では約9です。`predict` はこの式だけを計算します。実際に測った `y` は採点側で使います。

### コピーする範囲

- C++の枠を一つ選び、`#include` から `main` の末尾までをコピーします。補助型も同じ枠にあります。各例が独立しているので複数の `main` を同時に貼らないでください。
- ヘッダは同じ場所に置きます。単一ファイル提出では、先頭のローカルinclude行を、ヘッダ冒頭からテストの `#if __INCLUDE_LEVEL__ == 0` の**手前まで**の内容で置き換えます。テスト用の `main` は含めません。標準ライブラリのincludeは残します。
- 問題の入力を読む箇所、未知値の範囲、`predict`、損失、予算、出力を見直します。固定回数は小さな入力で試すための設定です。時間制限に合わせる手順はA06、A13、S33にあります。
- 一つの例で `using S = ...` が変われば、観測、提案、セッション、予算の型も同じ `S` に合わせます。

### 実行方法

各プログラムを個別に `demo.cpp` へコピーし、ヘッダを同じ場所に置きます。対応する入力例を `input.txt` として保存します。GCCとlibstdc++を使います。

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-expansion-to-defined demo.cpp -o demo
./demo < input.txt
```

付属一式ではヘッダがルート、サンプルと入力が `examples/sample/` にあります。例えばS06Bは次のように実行できます。

```bash
g++ -std=c++20 -O2 -I. examples/sample/sample_06b_v17.cpp -o demo
./demo < examples/sample/sample_06b_v17.in
```

- 入力は空白または改行で区切ります。行数・要素数は非負の整数、添字は特に記載がなければ0始まりです。値域、インデックス、必要なデータ数などは各例の条件を満たす入力を用意してください。
- 出力例は実際の実行で得た標準出力です。`std::cerr` で表示する診断は分けています。時間、乱数種、浮動小数点演算、標準ライブラリにより数値は変動します。読み方の欄で値の意味を確認してください。
- `NO_ESTIMATE`、`NO_SAMPLES`、`NOT_ENOUGH_SAMPLES` は各プログラムが決めた出力です。ライブラリから受け取るのは状態や集計、実行状況です。実際の提出形式に応じて結果が空のときの動作も決めてください。

## 問題を解く途中で困ったら

### F01. 症状別に確認する

| 症状 | まず確認すること | 詳細 |
|---|---|---|
| `result.state` が空 | `stop` と `synchronized` を確認。予算0、再同期の途中、全開始点の禁止を切り分ける | A05、A06 |
| 初期候補が全て禁止 | 制約を満たす一組で `restart`。非負成分の合計や順列を保つ提案を作る | A07、S21、S22、S26 |
| 標本数が0 | `warmup_remaining()` と `sample_stride`。毎回 `solve` を挟んで準備を再設定していないか | A08 |
| 日ごとに答えが古い | 同一測定の二重登録、外部データ変更の通知漏れ、`best` の寿命 | A07、S13、S14 |
| 確率が1を超える、件数が小さすぎる | ロジット、対数平均を観測単位へ戻したか。期間の換算も確認する | A03、S09、S10 |
| 推定値が上下限に偏る | 単位と識別可能性、範囲、正の尺度の対数項、全勝・全敗の偏り | A01、S07、S34 |
| 同じデータで毎回判断が違う | 固定回数で開始点と乱数種を変えて確認。鎖が別々の峰に留まっていないか | A09、S18 |
| 計算を分けると標本平均が変 | `sample` は呼び出すたびに集計を新しく作る。外部の合算では `revision` と予測先を確認 | A08、S17 |
| ターン後半ほど遅い | `terms`、各候補で読む総行数、状態コピー、集計する選択肢の数を測る | A13、S20 |
| `sample` がコンパイルできない | 提案が採取可能か、戻り値が `double` またはその配列かを確認。整数なら変換 | A08、A10 |
| `mean_prediction` が呼べない | 独自損失に `mean` があるか。自分で変換する場合は `prediction` を使う | A02、S28、S32 |
| コード結合後に `main` が重複 | テスト用の条件付きブロックと、別の例の `main` が混ざっていないか | S00 |

### F02. 提出前のチェック

- 問題の番号の基準、数値の単位、整数への変換、最小化と最大化の向きを確認する。
- 入力から答えを直接読める小例を一つ作り、手計算と照合する。禁止条件以外で評価が無限大にならないことも見る。
- 提出出力から例題専用の診断や失敗表示を外す。対話形式では出力後にフラッシュする。
- 予算0、空の標本、実行可能な状態がない場合に提出できる答えを決める。ターンの期限には入力、行登録、集計、出力の余裕を持たせる。
- `-ffast-math` は使わない。状態・演算の中間値を型に収め、`assert` を無効化しても必要な処理が消えないようにする。

## 1　係数・種類・誤差と周期

### S01. 三入力の一次式を当てはめ、別の入力で予測する

**使う機能**　`Observation`、`weight`、`Gaussian`

**問題**　装置の三つの設定値と表示値を測定しました。測定ごとに精度と重みが分かっています。四係数を推定し、未測定の設定でも表示を予測します。

$$f(x)=a_ {1}x_ {1}+a_ {2}x_ {2}+a_ {3}x_ {3}+b$$

**入力**　先頭に観測数 `N`、続くN行に `x1 x2 x3 y sigma weight`、最後に予測先 `q1 q2 q3` を与えます。`sigma` は正、`weight` は0以上です。係数の範囲は全て−10から10です。

**出力**　1行目に `a1 a2 a3 b`、2行目に予測先での表示を出します。

**コード**　`sample_01_v17.cpp`

```cpp
// 三つの特徴量と測定精度から四係数を推定
// 入力列を増やすときは Input、入力ループ、係数登録、predict、出力をそろえる。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>; // 標準状態を用いる推定器。
    using Input = std::array<double, 3>;
    // 三入力と、観測値・既知の誤差・重みを持つ行。
    using Row = S::Observation<Input>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    // [入力] 全行同じ精度なら下の読み取りから scale と weight を外し、既定値1を使える。
    std::vector<Row> rows(n);
    // sigmaはscaleへ。
    for (auto& r : rows) {
        std::cin >> r.input[0] >> r.input[1] >> r.input[2] >> r.value >> r.scale
            >> r.weight;
    }

    Input query;
    for (double& x : query) {
        std::cin >> x;
    }

    S::Parameters p; // 四つの未知係数を登録する。

    // a1の初期値0、上下限-10と10。提案幅は省略時に範囲から設定。
    const auto a1 = p.real(0, -10, 10);
    const auto a2 = p.real(0, -10, 10); // a2も実数。戻り値はreal配列内の添字。
    // a3も実数。係数の単位に応じて範囲を変更する。
    const auto a3 = p.real(0, -10, 10);
    const auto b = p.real(0, -10, 10); // 切片bの初期値と範囲。

    // 入力と候補状態から予測する純粋な関数。
    auto predict = [=](const Input& x, const McmcState& s) {
        // 登録した添字で未知係数を読む。
        return s.real[a1] * x[0] + s.real[a2] * x[1] + s.real[a3] * x[2] + s.real[b];
    };

    // 既定Gaussianが正規損失を返し、観測モデルが重みを掛ける。
    auto model = S::make_observation_model(std::move(rows), predict);

    // 初期値・範囲・観測を所有する実行器を作る。
    auto session = S::make_numeric_session(p, std::move(model));

    // 8万回の提案を上限に最良候補を探す。
    const auto r = session.solve(S::Budget::for_steps(80'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }
    // 結果は状態のコピーを所有し、後の再実行後も保持できる。
    const auto& s = *r.state;

    std::cout << std::setprecision(10) << s.real[a1] << ' ' << s.real[a2] << ' '
              << s.real[a3] << ' ' << s.real[b] << '\n';

    // 同じモデルで未観測入力の予測を計算する。
    std::cout << session.model().prediction(query, s) << '\n';
}
```

**入力例**

```text
8
-1 -1 -1 1.3 0.2 1
-1 -1 1 2.7 0.2 1
-1 1 -1 -4.3 0.2 1
-1 1 1 -3.7 0.2 1
1 -1 -1 5.7 0.2 1
1 -1 1 6.3 0.2 1
1 1 -1 -0.7 0.2 1
1 1 1 0.7 0.2 1
1 2 3
```

**出力例**

```text
1.99959483 -2.999728007 0.5000212205 0.9996748199
-1.500122702
```

**読み方**　入力例の四係数は約2、−3、0.5、1です。予測先では $2-6+1.5+1=-1.5$ になります。測定の標準偏差は `r.scale` に入れます。`p.real` に指定する移動幅とは役割が異なります。

**似た問題**　倍率と切片が整数ならS02。

### S02. 係数が整数に限られる一次式

**使う機能**　`integer`、`discrete`

**問題**　表示が $a_ {1}x_ {1}+a_ {2}x_ {2}+a_ {3}x_ {3}+b$ と予測でき、倍率三つと切片は整数しか取れません。予測と実測の二乗誤差の合計を小さくします。

**入力**　`N` の後にN行の `x1 x2 x3 y`。係数は−10以上10以下の整数です。入力と測定値は小数でも構いません。

**出力**　整数の `a1 a2 a3 b` を順に出します。

**コード**　`sample_02_v17.cpp`

```cpp
// 各倍率と切片を整数に限定
// 係数の下限と上限は integer の第2、第3引数。実数へ替える成分は参照配列も変更する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>; // 標準状態McmcStateを使う推定器。
    using Input = std::array<double, 3>;
    // inputに三入力、valueに観測値を入れる。
    using Row = S::Observation<Input>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }
    // 観測行をn件用意。scale=1、weight=1が既定値。
    std::vector<Row> rows(n);
    for (auto& r : rows) {
        std::cin >> r.input[0] >> r.input[1] >> r.input[2] >> r.value;
    }

    S::Parameters p; // 未知変数の初期値と探索範囲を登録する。

    const auto a1 = p.integer(0, -10, 10); // 整数a1の初期値0と両端を含む範囲。
    const auto a2 = p.integer(0, -10, 10); // 戻り値はdiscrete配列の添字。
    const auto a3 = p.integer(0, -10, 10); // 実数用real配列の添字とは別管理。
    const auto b = p.integer(0, -10, 10); // 切片も整数に限定。

    // [予測] 実数入力との積は double で計算。係数の格納先は整数とカテゴリで共通。
    auto predict = [=](const Input& x, const McmcState& s) {
        // 整数係数を読む。
        return static_cast<double>(s.discrete[a1]) * x[0]
             + static_cast<double>(s.discrete[a2]) * x[1]
             + static_cast<double>(s.discrete[a3]) * x[2]
             + static_cast<double>(s.discrete[b]);
    };

    // 既定Gaussianで観測を比較。
    auto session =
        S::make_numeric_session(p, S::make_observation_model(std::move(rows), predict));

    // 整数候補の探索予算。
    const auto r = session.solve(S::Budget::for_steps(60'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }
    // 丸め不要の整数推定値。
    for (auto j : {a1, a2, a3, b}) {
        std::cout << r.state->discrete[j] << ' ';
    }

    std::cout << '\n';
}
```

**入力例**

```text
8
-1 -1 -1 1
-1 -1 1 3
-1 1 -1 -5
-1 1 1 -3
1 -1 -1 5
1 -1 1 7
1 1 -1 -1
1 1 1 1
```

**出力例**

```text
2 -3 1 1
```

**読み方**　四つの未知値を `integer` で登録し、結果を `discrete` から読みます。入力例の3番目の係数は1です。整数を小数の入力と掛けるときだけ `double` に変換します。

**似た問題**　グループの合計だけ測れるならS27。

### S03. 一次・二次・正弦の種類と係数を一緒に推定する

**使う機能**　`category`、`discrete`

**問題**　全測定に共通する種類 $t$ により、表示が $ax+b$、 $ax^2+b$、 $a\sin x+b$ のいずれかに決まります。番号は順に1、2、3です。実数の倍率と切片も求めます。

**入力**　`N` の後にN行の `x y`。正弦の入力はラジアンです。

**出力**　`t a b`。プログラム内部の種類IDに1を足して出力します。

**コード**　`sample_03_v17.cpp`

```cpp
// 未知の式を種類IDで切り替える
// 式を追加する場合、category の種類数、basis の分岐、出力IDをまとめて変える。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>; // 実数とカテゴリを同時に扱う。
    using Row = S::Observation<double>; // 入力xと観測yを持つ行。

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    std::vector<Row> rows(n); // scale=1、weight=1を利用。
    for (auto& r : rows) {
        std::cin >> r.input >> r.value;
    }

    S::Parameters p; // 各種類で共通のa,bと種類IDを登録。
    const auto a = p.real(0, -10, 10); // aの初期値0と範囲。
    const auto b = p.real(0, -10, 10); // bの初期値0と範囲。
    const auto kind = p.category(0, 3); // 初期ID0、候補数3。格納値は0,1,2。

    // 種類を指定してユーザー関数を実行。
    auto predict = [=](double x, const McmcState& s) {
        const auto t = s.discrete[kind]; // カテゴリはdiscreteから読む。

        // [予測] 種類によって係数も違う場合は種類別に登録し、t で係数を選ぶ。
        const double basis = t == 0 ? x : t == 1 ? x * x : std::sin(x);
        return s.real[a] * basis + s.real[b]; // a,bはrealから読む。
    };

    // 損失はGaussian。
    auto session =
        S::make_numeric_session(p, S::make_observation_model(std::move(rows), predict));

    // 種類変更も含めた探索予算。
    const auto r = session.solve(S::Budget::for_steps(100'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // tを1始まりへ戻す。
    std::cout << std::setprecision(10) << r.state->discrete[kind] + 1 << ' '
              << r.state->real[a] << ' ' << r.state->real[b] << '\n';
}
```

**入力例**

```text
7
-3 0.71775998388
-2 -0.818594853651
-1 -0.682941969616
0 1
1 2.68294196962
2 2.81859485365
3 1.28224001612
```

**出力例**

```text
3 1.999862916 1.000024312
```

**読み方**　種類3が選ばれます。入力が0の近くに偏ると正弦と一次の差が小さくなります。複数の式が同じデータを説明できる場合、最もよく合う一組だけで種類がほぼ確定したとは言えません。

**似た問題**　式が日付で一度変わるならS15。

### S04. 入力に対して表示が頭打ちになる曲線

**使う機能**　`real`、`predict`

**問題**　入力0での基準値 $c$、増加可能な幅 $a$、その半分に達する入力 $b$ を求めます。

$$f(x)=c+\frac{ax}{b+x}$$

**入力**　`N` とN行の `x y`。入力は非負です。 $b$ は0.05以上にして分母を正にします。

**出力**　`a b c`。入力が十分に大きいときの表示上限は $a+c$ です。

**コード**　`sample_04_v17.cpp`

```cpp
// 非線形な飽和曲線の係数を推定
// c は入力0での値、a はそこからの増加幅、b は半分まで増える入力。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>; // 非線形でも予測関数の形をそのまま使う。
    using Row = S::Observation<double>; // 投入量と出力。

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    std::vector<Row> rows(n); // 正規誤差の標準観測行。
    // 分母の安全性に必要な入力条件。
    for (auto& r : rows) {
        std::cin >> r.input >> r.value;
        assert(r.input >= 0);
    }

    S::Parameters p; // 未知パラメータの範囲を定義。
    const auto a = p.real(1, 0, 10); // 最大増分は非負。
    const auto b = p.real(1, 0.05, 10); // 正の下限で分母0を避ける。
    const auto c = p.real(0, -5, 5); // 基礎出力。

    // [予測] x=0 と x=b で手計算する。負の入力を許す場合は分母の条件から設計し直す。
    auto predict = [=](double x, const McmcState& s) {
        return s.real[a] * x / (s.real[b] + x) + s.real[c];
    };

    // 予測を損失へ接続。
    auto session =
        S::make_numeric_session(p, S::make_observation_model(std::move(rows), predict));

    // 相関する係数なので少し多めの予算。
    const auto r = session.solve(S::Budget::for_steps(100'000));
    // 有限の候補を確認。
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    std::cout << std::setprecision(10) << r.state->real[a] << ' ' << r.state->real[b] << ' '
              << r.state->real[c] << '\n';
}
```

**入力例**

```text
6
0 1
0.5 1.8
1 2.33333333333
2 3
4 3.66666666667
8 4.2
```

**出力例**

```text
3.994608738 1.987905515 0.9984372655
```

**読み方**　出力がほぼ4、2、1なので、基準値1、上限5です。入力2の表示3が、基準値と上限の中間に当たります。

**似た問題**　表示器が上限で止まるならS24。

### S05. 外れ値が混じった直線にHuber損失を使う

**使う機能**　`Huber`、`scale`

**問題**　ほとんどの測定は直線に沿い、まれに大きく外れます。どの測定が外れ値かは分かりません。通常時の尺度を0.1とし、標準化したずれの大きさが1.345を超えた部分を一次式で採点します。

**入力**　`N` とN行の `x y`。

**出力**　傾きと切片です。

**コード**　`sample_05_v17.cpp`

```cpp
// 外れ値を含む直線の推定
// 通常のずれの大きさは row.scale、外れ値を弱め始める位置は Huber の引数で決める。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    std::vector<Row> rows(n);
    for (auto& r : rows) {
        std::cin >> r.input >> r.value;
    }

    // [状態] 初期値と上下限を問題に合わせる。登録時の添字で結果を読む。
    S::Parameters p;
    const auto a = p.real(0, -10, 10); // 傾きaは実数、初期値0、範囲[-10,10]。
    const auto b = p.real(0, -10, 10); // 切片bも実数、初期値0、範囲[-10,10]。

    // [予測] ここは一次式。入力を変えるときは Row、読み取り、式の3か所をそろえる。
    auto predict = [=](double x, const McmcState& s) {
        return s.real[a] * x + s.real[b];
    };

    // 通常時の誤差尺度。外れ値の大きさを入れる値ではない。
    for (auto& row : rows) {
        row.scale = 0.1;
    }

    // [採点] この設定の切替点は残差の絶対値 0.1×1.345。尺度としきい値を区別する。
    auto model = S::make_observation_model(std::move(rows), predict, S::Huber{1.345});

    // 範囲と損失を使って探索する。
    auto session = S::make_numeric_session(p, std::move(model));

    // 6万遷移を上限にする。
    const auto r = session.solve(S::Budget::for_steps(60'000));

    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // 推定したa,b。
    std::cout << std::setprecision(10) << r.state->real[a] << ' ' << r.state->real[b]
              << '\n';
}
```

**入力例**

```text
10
0 1
1 3
2 5
3 7
4 9
5 41
6 13
7 15
8 17
9 19
```

**出力例**

```text
2.000910101 1.01091782
```

**読み方**　入力5の表示41が近くの点から大きく外れています。Huberでもこの測定の影響は少し残ります。`S::Huber{1.345}` を `S::Gaussian{}` に変更して、同じ入力の推定値を比較できます。

**似た問題**　信頼度を個別に与えるならS31。

### S06. 傾きに関する事前情報で解を絞る

**使う機能**　`prior`、`gaussian_loss`

**問題**　観測が一件だけでは、傾き $a$ と切片 $b$ を別々に決められません。別の情報から、傾きは2の近くに集まり、切片には幅を持たせたいとします。二つの事前分布を独立な正規分布とみなします。定数を省いた評価は次の式です。

$$E=\frac{1}{2}\sum_ {i=1}^{N}(y_ {i}-ax_ {i}-b)^2+\frac{(a-2)^2}{2\cdot0.5^2}+\frac{b^2}{2\cdot10^2}$$

**入力**　`N` とN行の `x y`。各行の測定尺度、重みは1です。

**出力**　正規損失と事前項の合計を小さくする `a b` です。

**コード**　`sample_06_v17.cpp`

```cpp
// 観測が少ないときに係数の事前情報を足す
// 中心とばらつきは prior 内、動ける範囲は real で調整。両方を同じ単位にする。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    std::vector<Row> rows(n);
    for (auto& r : rows) {
        std::cin >> r.input >> r.value;
    }

    // [状態] 初期値と上下限を問題に合わせる。登録時の添字で結果を読む。
    S::Parameters p;
    const auto a = p.real(0, -10, 10); // 傾きaは実数、初期値0、範囲[-10,10]。
    const auto b = p.real(0, -10, 10); // 切片bも実数、初期値0、範囲[-10,10]。

    // [予測] ここは一次式。入力を変えるときは Row、読み取り、式の3か所をそろえる。
    auto predict = [=](double x, const McmcState& s) {
        return s.real[a] * x + s.real[b];
    };

    // [事前項] 第一引数は今回の係数値。観測が何行に増えても一度だけ足す。
    auto prior = [=](const McmcState& s) { // 観測全体に一度だけ加える事前項。
        // 狭い0.5はaを強く拘束する。
        return S::gaussian_loss(s.real[a], 2, 0.5) + S::gaussian_loss(s.real[b], 0, 10);
    };

    // 損失の後ろに事前項を渡す。
    auto model = S::make_observation_model(std::move(rows), predict, S::Gaussian{}, prior);

    // 観測と事前知識を合わせて比較する。
    auto session = S::make_numeric_session(p, std::move(model));

    // 一意な観測解がなくても事前項で選べる。
    const auto r = session.solve(S::Budget::for_steps(80'000));

    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // 推定したa,b。
    std::cout << std::setprecision(10) << r.state->real[a] << ' ' << r.state->real[b]
              << '\n';
}
```

**入力例**

```text
1
1 5
```

**出力例**

```text
2.007342789 2.963054074
```

**読み方**　入力例は $a+b$ が5付近という情報しか持ちません。傾きには標準偏差0.5、切片には10を与えたため、傾きは2付近、切片は3付近になります。`prior` の項を外すと、観測に合う組を区別する根拠が消えます。

**似た問題**　種類ごとの事前確率が分かるならS06B。

### S06B. 種類Aの出荷比率が80%のとき、成功を観測した後の確率を求める

**使う機能**　`category`、`prior`、`bernoulli_loss`、`sample`

**問題**　AかBの装置が一台あります。全試験で種類は共通です。出荷比率はAが80%、Bが20%。各試験の設定によって、種類ごとの成功確率が異なります。種類を決めた後の各試験結果は独立とします。

**入力**　`N` とN行の `pA pB result`。各成功率は0より大きく1未満。成功なら1、失敗なら0です。`N` が0なら出荷比率だけが情報になります。

**出力**　最も評価値の小さい種類と、種類Aである確率の標本推定値です。

**コード**　`sample_06b_v17.cpp`

```cpp
// 共通する装置の種類とその確率
// 別の二種類なら入力の成功率2列と prior の B の確率を変更。出荷比率は全試験で共通。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;             // 標準状態の実数・離散配列を使う。
    using Rates = std::array<double, 2>;  // 添字0がA、1がB。各試験の既知の成功率。
    using Row = S::Observation<Rates>;    // inputに成功率の組、valueに実際の成否を入れる。

    int n;
    if (!(std::cin >> n) || n < 0) {
        return 1;
    }
    std::vector<Row> rows(n);  // 0件なら事前情報だけで推定する。
    for (auto& row : rows) {
        std::cin >> row.input[0] >> row.input[1] >> row.value;
    }

    S::Parameters p;                     // 未知なのは装置の種類だけ。
    const auto type = p.category(0, 2);  // 開始IDは0、種類数は2。戻り値はdiscreteの添字。

    // 観測前の装置の割合。初期値や各試験の成功率とは別に設定する。
    auto prior = [type](const McmcState& s) {
        // ID 1 は B。B の事前確率は 0.2、A は 0.8。
        return S::bernoulli_loss(s.discrete[type], 0.2);
    };

    // [予測] 種類IDを入力列の添字として使う。列の順序と B のラベルを一致させる。
    auto predict = [type](const Rates& rates, const McmcState& s) {
        return rates[static_cast<std::size_t>(s.discrete[type])];
    };

    // 一行分の損失。全行の重みは1。ここにpriorを加えない。
    auto loss = [](const McmcState&, const Row& row, double success) {
        return S::bernoulli_loss(row.value, success);
    };

    // 第3引数が各試験の損失、第4引数が装置一台分の事前項。
    auto model = S::make_observation_model(std::move(rows), predict, loss, prior);
    auto session = S::make_numeric_session(p, std::move(model));  // 同じモデルを両方で使う。

    const auto best = session.solve(S::Budget::for_steps(1'000));  // 合計点が最小の候補を探す。
    if (!best.state) {  // 有限の候補がなければIDを読まない。
        return 1;
    }

    // Aなら1、Bなら0。平均がAの出現割合になる。予算には準備の試行も含む。
    const auto samples = session.sample(
        S::Budget::for_steps(51'000),
        [type](const McmcState& s) {
            return s.discrete[type] == 0 ? 1.0 : 0.0;
        });

    const auto pa = samples.summary.mean();  // 標本がなければ空。
    if (!pa) {
        return 1;
    }
    const char id = best.state->discrete[type] == 0 ? 'A' : 'B';  // solveの結果。
    std::cout << id << ' ' << std::fixed << std::setprecision(4) << *pa << '\n';
}
```

**入力例**

```text
1
0.25 0.75 1
```

**出力例**

```text
A 0.5718
```

**読み方**　成功したAの割合は $0.8\cdot0.25=0.2$、成功したBは $0.2\cdot0.75=0.15$。成功を観測した後のAの確率は $0.2/(0.2+0.15)=4/7$ です。事前項に使う `bernoulli_loss` は「Bなら1」の値を、行損失に使う同じ関数は「成功なら1」の値を受けます。

確率を知るために、`sample` でAなら1.0、Bなら0.0を返します。出力の先頭は `solve` の結果で、後半はこの指示値の平均です。候補が二つだけなら、このように手計算でも検算できます。

**似た問題**　種類別の費用で行動を選ぶならS35。

### S07. 四係数と共通の標準偏差を同時に推定する

**使う機能**　`gaussian_loss`、`loss`

**問題**　測定ごとの標準偏差が分からず、全測定で同じと考えます。四係数に加えて共通の標準偏差も求めます。各行の残差を $r_ {i}$ とすると、評価式は次の形です。

$$E=\frac{\sum_ {i=1}^{N}r_ {i}^{2}}{2\sigma^2}+N\log\sigma$$

**入力**　`N` とN行の `x1 x2 x3 y`。全行の重みは1、推定する標準偏差は0.01以上3以下です。

**出力**　`a1 a2 a3 b sigma` の順です。

**コード**　`sample_07_v17.cpp`

```cpp
// 三入力の係数と測定誤差を一緒に求める
// 測定条件ごとに精度が違う場合は sigma を条件別に登録し、行から添字を選ぶ。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>; // 標準状態McmcStateを使う推定器。
    using Input = std::array<double, 3>;
    // inputに三入力、valueに観測値を入れる。
    using Row = S::Observation<Input>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }
    // 観測行をn件用意。scale=1、weight=1が既定値。
    std::vector<Row> rows(n);
    for (auto& r : rows) {
        std::cin >> r.input[0] >> r.input[1] >> r.input[2] >> r.value;
    }

    S::Parameters p; // 未知変数の初期値と探索範囲を登録する。

    // a1の初期値0、上下限-10と10。提案幅は省略時に範囲から設定。
    const auto a1 = p.real(0, -10, 10);
    const auto a2 = p.real(0, -10, 10); // a2も実数。戻り値はreal配列内の添字。
    // a3も実数。係数の単位に応じて範囲を変更する。
    const auto a3 = p.real(0, -10, 10);
    const auto b = p.real(0, -10, 10); // 切片bの初期値と範囲。

    // 入力と候補状態から予測する純粋な関数。
    auto predict = [=](const Input& x, const McmcState& s) {
        // 登録した添字で未知係数を読む。
        return s.real[a1] * x[0] + s.real[a2] * x[1] + s.real[a3] * x[2] + s.real[b];
    };

    // 共通sigmaを正の実数として登録。下限は測定精度に合わせる。
    const auto sigma = p.real(0.5, 0.01, 3);

    // [採点] 尺度は候補ごとに変わる。二乗項だけで済ませず、log(sigma) も毎行足す。
    auto loss = [=](const McmcState& s, const Row& row, double predicted) {
        // log sigmaを含む。行の重みは観測モデルで掛ける。
        return S::gaussian_loss(row.value, predicted, s.real[sigma]);
    };

    // 独自損失を指定。
    auto session =
        S::make_numeric_session(p, S::make_observation_model(rows, predict, loss));

    // 係数とsigmaを同じ予算で探索。
    const auto r = session.solve(S::Budget::for_steps(140'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }
    // 四係数と共通sigma。
    for (auto j : {a1, a2, a3, b, sigma}) {
        std::cout << std::setprecision(10) << r.state->real[j] << ' ';
    }

    std::cout << '\n';
}
```

**入力例**

```text
8
-1 -1 -1 1.3
-1 -1 1 2.7
-1 1 -1 -4.3
-1 1 1 -3.7
1 -1 -1 5.7
1 -1 1 6.3
1 1 -1 -0.7
1 1 1 0.7
```

**出力例**

```text
1.999758287 -2.999845922 0.4994761444 0.9996262249 0.2001452087
```

**読み方**　最後の値は約0.2です。`gaussian_loss` で各行の尺度の対数を含めます。残差が全て0なら、標準偏差を小さくし続ける方向に評価値が下がります。正の下限は装置の精度に合わせます。

**似た問題**　残差から後計算できるならS08。

### S08. 同じデータの残差から二種類の尺度を出す

**使う機能**　`prediction`、`model`

**問題**　三つの入力に倍率を掛けて足し、切片を加えた一次式を使います。先に四係数だけを推定し、残差から誤差の大きさを計算します。共通の精度を仮定しているので、係数の推定時には尺度1を使えます。

**入力**　`N` とN行の `x1 x2 x3 y`。`N` は5以上とし、三つの入力列と切片の列が一次独立になるようにします。

**出力**　四係数に続いて、残差平方和を $Q$ としたときの $\sqrt{Q/N}$ と $\sqrt{Q/(N-4)}$ を出します。

**コード**　`sample_08_v17.cpp`

```cpp
// 直線モデルの残差から共通の測定誤差を見積もる
// 自由に決める係数が d 個なら分母 n-4 を n-d に変更し、行数と列の独立性を確認する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>; // 標準状態McmcStateを使う推定器。
    using Input = std::array<double, 3>;
    // inputに三入力、valueに観測値を入れる。
    using Row = S::Observation<Input>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }
    // 観測行をn件用意。scale=1、weight=1が既定値。
    std::vector<Row> rows(n);
    for (auto& r : rows) {
        std::cin >> r.input[0] >> r.input[1] >> r.input[2] >> r.value;
    }

    S::Parameters p; // 未知変数の初期値と探索範囲を登録する。

    // a1の初期値0、上下限-10と10。提案幅は省略時に範囲から設定。
    const auto a1 = p.real(0, -10, 10);
    const auto a2 = p.real(0, -10, 10); // a2も実数。戻り値はreal配列内の添字。
    // a3も実数。係数の単位に応じて範囲を変更する。
    const auto a3 = p.real(0, -10, 10);
    const auto b = p.real(0, -10, 10); // 切片bの初期値と範囲。

    // 入力と候補状態から予測する純粋な関数。
    auto predict = [=](const Input& x, const McmcState& s) {
        // 登録した添字で未知係数を読む。
        return s.real[a1] * x[0] + s.real[a2] * x[1] + s.real[a3] * x[2] + s.real[b];
    };

    // N-4を分母にするため。入力列の一次独立性も利用側で確かめる。
    assert(n > 4);

    // scale=1なので残差二乗和を最小化。
    auto session = S::make_numeric_session(p, S::make_observation_model(rows, predict));

    // 四係数だけを探索。
    const auto r = session.solve(S::Budget::for_steps(100'000));
    // 評価済みの結果か確認。
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // [再計算] 全行の標準偏差と重みが共通の例。正則化や強い制約を入れると自由度の式も変わる。
    double sse = 0;
    // 入力観測はコピーして残したので残差に再利用できる。
    for (const auto& row : rows) {
        // 各行の観測−予測。
        const double residual = row.value - session.model().prediction(row.input, *r.state);
        sse += residual * residual;
    }
    // 四係数を出力。
    for (auto j : {a1, a2, a3, b}) {
        std::cout << std::setprecision(10) << r.state->real[j] << ' ';
    }

    // 後者はsigmaそのものの不偏推定量ではない。
    std::cout << std::sqrt(sse / n) << ' ' << std::sqrt(sse / (n - 4)) << '\n';
}
```

**入力例**

```text
8
-1 -1 -1 1.3
-1 -1 1 2.7
-1 1 -1 -4.3
-1 1 1 -3.7
1 -1 -1 5.7
1 -1 1 6.3
1 1 -1 -0.7
1 1 1 0.7
```

**出力例**

```text
2.000275564 -2.997846697 0.4992173952 0.998523184 0.2000187644 0.2828692493
```

**読み方**　例は8行なので、二つの値の比は $\sqrt{8/(8-4)}=\sqrt{2}$ です。約0.20と約0.28の違いは分母で説明できます。前者は正規誤差の最尤推定に対応します。独立、平均0、等分散の誤差で、係数の境界や制約が効かない通常の最小二乗なら、後者の二乗が分散の不偏推定量です。標準偏差自体の不偏性までは意味しません。

**似た問題**　標準偏差の不確かさも扱うならS30。

### S30. 正の尺度を対数で扱い、最尤値と分布の平均を求める

**使う機能**　`prior`、`sample`、`gaussian_loss`

**問題**　中心0の正規誤差を観測しました。標準偏差の最尤値と、標準偏差に一様な事前分布を置いた場合の観測後の平均を知りたいとします。

**入力**　`N` とN個の誤差。`N` は1以上です。標準偏差の範囲は0.1から4です。

**出力**　標準偏差の最尤値の近似、標本から求めた標準偏差の平均です。

**コード**　`sample_30_v17.cpp`

```cpp
// 正の尺度を対数に変換して動かす
// 元の尺度と対数のどちらに一様な事前分布を置くかで prior が変わる。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>; // 状態はsigmaではなくu=log sigma。
    // inputは使わない番号、valueは平均0からの誤差。
    using Row = S::Observation<int>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    assert(n > 0);
    std::vector<Row> rows(n); // この損失では状態から尺度を読む。
    // 既知平均からの誤差を渡す。
    for (int i = 0; i < n; ++i) {
        rows[i].input = i;
        std::cin >> rows[i].value;
    }

    S::Parameters p; // 正のsigmaを対数で表現。
    // 初期sigma=1、範囲[0.1,4]。
    const auto u = p.real(0, std::log(0.1), std::log(4.0));

    // 誤差の平均は既知の0。
    auto predict = [](int, const McmcState&) {
        return 0.0;
    };

    // sigmaへ戻して正規損失。
    auto loss = [=](const McmcState& s, const Row& row, double y) {
        return S::gaussian_loss(row.value, y, std::exp(s.real[u]));
    };

    // 最良値だけなら単なる変数の置換。
    auto optimizer =
        S::make_numeric_session(p, S::make_observation_model(rows, predict, loss));

    // sigmaの尤度が最大になる候補を探す。
    const auto best = optimizer.solve(S::Budget::for_steps(30'000));
    if (!best.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // sigmaに一様な事前を置くため、uの密度にはexp(u)を掛ける。
    // [事前項] 元の尺度に一様なら -u。対数に一様なら、この補正項を外す。
    auto prior = [=](const McmcState& s) {
        return -s.real[u];
    };

    S::Param param;
    param.warmup_steps = 2000; // 採取用の準備量。

    // 採取用の別目的関数。
    auto sampler = S::make_numeric_session(
        p, S::make_observation_model(rows, predict, loss, prior), param);

    // uの平均でなくsigmaの平均を集計。
    const auto r = sampler.sample(S::Budget::for_steps(102'000), [=](const McmcState& s) {
        return std::exp(s.real[u]);
    });
    // 0標本なら平均なし。
    if (!r.summary.mean()) {
        // 標本なし。準備の残りと採取の間隔を確認し、続行するか予備の答えを使う。
        std::cout << "NO_SAMPLES\n";
        return 0;
    }

    // 最尤値と平均は別物。
    std::cout << std::setprecision(10) << std::exp(best.state->real[u]) << ' '
              << *r.summary.mean() << '\n';
}
```

**入力例**

```text
4
-1 1 -1 1
```

**出力例**

```text
1 1.453978904
```

**読み方**　誤差は全て絶対値1なので、二乗平均の平方根は1です。採取では $u=\log\sigma$ を動かします。元の尺度で一様な事前分布を表すには、 $u$ 上の密度に変換係数 $\exp(u)$ を掛けます。事前項が $-u$ になる理由です。標本ごとに元の尺度へ戻してから平均します。倍率の校正誤差など、尺度の見積もりを一つ答える場合、真の標準偏差に対する二乗誤差を重視するなら、標本から求めた平均を使います。

**似た問題**　係数も未知ならS07。

### S36. 一日ごとに増減する利用量を、別の時刻で予測する

**使う機能**　`real`、`predict`、`prediction`

**問題**　利用量の平均が周期 $P$ で変わります。時刻 $t$ に対する平均を次のように表し、中心、振幅、別の時刻の平均を求めます。

$$f(t)=b+c\cos(2\pi t/P)+h\sin(2\pi t/P)$$

**入力**　`N period`、N行の `time value sigma`、予測先の時刻です。周期と標準偏差は正です。

**出力**　中心 $b$、振幅 $\sqrt{c^2+h^2}$、予測値の順です。

**コード**　`sample_36_v17.cpp`

```cpp
// 周期的に増減する利用量を観測し、別の時刻の平均利用量を予測する
// 周期を固定できるなら、各行の cos と sin を先に計算し入力に保存すると繰り返し計算を減らせる。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;

    // [入力] period と時刻は同じ単位。時刻は周期を超えてもよい。
    int n;
    double period;
    if (!(std::cin >> n >> period)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) std::cin >> r.input >> r.value >> r.scale;
    double query;
    std::cin >> query;

    // [状態] 値の中心、余弦の係数、正弦の係数。単位に合わせて範囲を替える。
    S::Parameters p;
    const auto base = p.real(0, -20, 20);
    const auto c = p.real(0, -10, 10);
    const auto h = p.real(0, -10, 10);

    // [予測] 周期の境目を連続にする。位相を直接動かす必要がない。
    // [単位] 1周期が2πラジアン。時間の単位を変えた場合は period と query にも反映する。
    const double omega = 2.0 * std::numbers::pi / period;
    auto predict = [=](double time, const McmcState& s) {
        const double angle = omega * std::remainder(time, period);
        return s.real[base] + s.real[c] * std::cos(angle) + s.real[h] * std::sin(angle);
    };

    // [採点] 測定誤差が正規分布と考え、各行の scale を使用。
    auto model = S::make_observation_model(std::move(rows), predict);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(60'000));
    if (!r.state) {
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }
    // [出力] 振幅は二係数の長さ。予測だけなら最後の項だけでよい。
    const auto& s = *r.state;
    std::cout << std::setprecision(10) << s.real[base] << ' '
              << std::hypot(s.real[c], s.real[h]) << ' '
              << fit.model().prediction(query, s) << '\n';
}
```

**入力例**

```text
4 24
0 13 0.2
6 14 0.2
12 7 0.2
18 6 0.2
30
```

**出力例**

```text
9.999837029 5.000222043 13.99999335
```

**読み方**　時刻0と12の平均から中心10、差の半分から余弦係数3が読めます。時刻6と18の差から正弦係数4が分かります。振幅は5で、時刻30は時刻6と同じ位相なので予測値は14です。周期が既知ならこの形は係数について線形です。制約や非線形な反応が加わる問題にも、時刻の表現を流用できます。

**似た問題**　物体が壁で反射するならS18。

### S15. 生産量が切り替わった日と前後の平均を当てる

**使う機能**　`integer`、`real`

**問題**　機械を一度だけ調整した日が分かりません。毎日の生産量から、前後それぞれの通常の生産量と、調整後の最初の日を答えます。日付は0始まりです。各日の誤差は独立で同じ標準偏差を持つとします。

**入力**　`N sigma`、続いて時系列順のN個の生産量です。2日以上、標準偏差は正、各区間の平均は0〜100とします。

**出力**　後半の初日、前半の平均、後半の平均です。

**コード**　`sample_15_v17.cpp`

```cpp
// ある日を境に機械の生産量が変わった。切替日と前後の平均を推定する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;
    int n;
    double sigma;
    if (!(std::cin >> n >> sigma)) return 1;

    // [入力] 日を0から番号付け。標準偏差が日ごとに分かるなら scale を個別に設定する。
    std::vector<Row> rows(n);
    for (int day = 0; day < n; ++day) {
        rows[day].input = day;
        std::cin >> rows[day].value;
        rows[day].scale = sigma;
    }

    // [状態] k は後半の初日。両区間に最低1日を残す。各区間に最低 L 日なら [L,n-L]。
    S::Parameters p;
    const auto k = p.integer(n / 2, 1, n - 1);
    const auto before = p.real(10, 0, 100);
    const auto after = p.real(10, 0, 100);

    // [予測] 前半と後半を別々の式にすれば、傾きも変わる問題へ拡張できる。
    auto predict = [=](int day, const McmcState& s) {
        return s.real[day < s.discrete[k] ? before : after];
    };

    // [採点] 連続値の正規誤差。外れ値が多いなら第3引数に S::Huber{} を渡す。
    auto model = S::make_observation_model(std::move(rows), predict);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(80'000));
    if (!r.state) return 1;
    const auto& s = *r.state;
    // [出力] 1始まりの日付で答える問題なら k の値に1を足す。
    std::cout << s.discrete[k] << ' ' << s.real[before] << ' ' << s.real[after] << '\n';
}
```

**入力例**

```text
8 0.5
2 3 4 8 9 10 8 10
```

**出力例**

```text
3 2.9999 8.99988
```

**読み方**　最初の3日が2、3、4で平均3、残り5日は平均9です。切替日は3になります。両区間に最低限必要な日数があるときは整数の範囲を狭めます。一回の切替だけで平均を当てる小問は、各区間の和と二乗和から全境界を比較して検算できます。

**似た問題**　変化する前の観測を捨てるならS13。

## 2　成否・件数・選択・観測の上限

### S09. 成功と失敗の記録から、指定した条件の成功率を求める

**使う機能**　`BernoulliLogit`、`prediction`、`mean_prediction`

**問題**　設定 $x$ ごとに試験を繰り返します。ロジットを $t=ax+b$ とし、成功する確率を $1/(1+\exp(-t))$ とします。

**入力**　`N`、N行の `x result`、最後に新しい設定 `q`。成功は1、失敗は0で、一試行一行です。

**出力**　設定 `q` に対するロジットと成功確率を並べます。

**コード**　`sample_09_v17.cpp`

```cpp
// 二値の試験で成功確率を予測
// 説明変数を増やすなら Row の入力と predict を変更。正例とする結果を先に1と決める。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    std::vector<Row> rows(n);
    for (auto& r : rows) {
        std::cin >> r.input >> r.value;
    }

    // [状態] 初期値と上下限を問題に合わせる。登録時の添字で結果を読む。
    S::Parameters p;
    const auto a = p.real(0, -10, 10); // 傾きaは実数、初期値0、範囲[-10,10]。
    const auto b = p.real(0, -10, 10); // 切片bも実数、初期値0、範囲[-10,10]。

    // [予測] ここで返すのは実数のロジット。採点前にシグモイドを掛けると二重変換になる。
    auto predict = [=](double x, const McmcState& s) {
        return s.real[a] * x + s.real[b];
    };

    double q;
    std::cin >> q;

    // yは必ず0か1。
    auto model = S::make_observation_model(std::move(rows), predict, S::BernoulliLogit{});

    // 予測はlogitのまま渡す。
    auto session = S::make_numeric_session(p, std::move(model));

    // 成功・失敗の対数尤度を使って比較。
    const auto r = session.solve(S::Budget::for_steps(70'000));
    // 空なら予測用の状態がない。
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // これは確率ではない。
    std::cout << std::setprecision(10) << session.model().prediction(q, *r.state) << ' ';

    // 0〜1の成功確率へ変換する。
    std::cout << session.model().mean_prediction(q, *r.state) << '\n';
}
```

**入力例**

```text
8
-1 0
-1 0
-1 0
-1 1
1 0
1 1
1 1
1 1
1
```

**出力例**

```text
1.09764971 0.7498194731
```

**読み方**　入力1の試験4件のうち成功が3件です。予測確率は約0.75、ロジットは $\log(0.75/0.25)=\log 3$ 付近になります。二つとも一組の推定係数を使った値です。複数の標本を使う場合は、標本ごとに確率へ変換してから平均します。

**似た問題**　試行数の集計表ならS28。

### S28. 成功数と試行数を集計した表から成功率を当てる

**使う機能**　`BernoulliLogit`、`mean`、`loss`

**問題**　入力ごとに試した回数が違い、成功回数の合計が与えられます。ロジットを $ax+b$ とし、同じ入力内では共通の確率で独立に成否が決まるとします。

**入力**　`N`、N行の `x wins total`、予測先 `q`。 `wins` と `total` は0以上の整数で成功数は試行数以下です。

**出力**　指定した入力での一試行の成功確率です。

**コード**　`sample_28_v17.cpp`

```cpp
// 条件ごとに成功数と試行数だけが分かる。新しい条件での成功率を予測する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    struct Row {
        double input;
        int wins, total;
    };
    int n;
    if (!(std::cin >> n)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) std::cin >> r.input >> r.wins >> r.total;
    double query;
    std::cin >> query;

    // [予測] ロジットを一次式で表す。x の範囲が大きければ先に規格化する。
    S::Parameters p;
    const auto a = p.real(0, -10, 10);
    const auto b = p.real(0, -10, 10);
    auto predict = [a, b](double x, const McmcState& s) {
        return s.real[a] * x + s.real[b];
    };

    // [集約] 成功と失敗の各損失を回数倍する。一試行ずつ行に展開する必要がない。
    // 組合せの数から来る定数は係数に依存しない。total をさらに重みとして掛けない。
    auto loss = [](const McmcState& s, const Row& r, double z) {
        const S::Observation<int> success{0, 1}, failure{0, 0};
        S::BernoulliLogit bern;
        return r.wins * bern(s, success, z) + (r.total - r.wins) * bern(s, failure, z);
    };
    auto model = S::make_observation_model(std::move(rows), predict, loss);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(40'000));
    if (!r.state) return 1;

    // [出力] 独自 loss には mean がないので、生のロジットを明示的に確率へ戻す。
    const double z = fit.model().prediction(query, *r.state);
    std::cout << S::BernoulliLogit::mean(z) << '\n';
}
```

**入力例**

```text
3
-1 10 40
0 20 40
1 30 40
2
```

**出力例**

```text
0.899993
```

**読み方**　設定−1、0、1で成功率はそれぞれ0.25、0.5、0.75です。傾きが $\log 3$、切片0に近く、入力2では約0.9です。各行を試行数分だけ展開する方法でも同じ係数を求められます。このコードの一候補の計算量は集計表の行数に比例します。

**似た問題**　1試行ずつ記録されていればS09。

### S34. 対戦履歴から、まだ対戦していない二人の勝率を予測する

**使う機能**　`BernoulliLogit`、`prior`、`mean_prediction`、`sample`

**問題**　選手ごとの強さを未知の実数で表し、二人の差を勝率のロジットとします。観測された他の組の勝敗を使い、次の一試合の勝率を推定します。

**入力**　`D N`、N行の `i j result`、最後に予測対象の二人の番号です。番号は0始まり、先に書いた選手が勝てば1、負ければ0です。引き分けはありません。

**出力**　予測対象の先頭の選手が勝つ確率です。

**コード**　`sample_34_v17.cpp`

```cpp
// 複数人の対戦履歴から未知の組の勝率を求める
// ホーム側の有利さも推定するなら、共通の補正係数を登録し予測時に足す。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Match = std::array<int, 2>;
    using Row = S::Observation<Match>;

    // [入力] 0始まりの選手番号 i, j と、i が勝てば1、負ければ0。引き分けは扱わない。
    int d, n;
    if (!(std::cin >> d >> n)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) {
        std::cin >> r.input[0] >> r.input[1] >> r.value;
    }
    Match query;
    std::cin >> query[0] >> query[1];

    // [状態] 強さの差だけが観測できる。選手0を固定し、全員分の添字を番号と合わせる。
    S::Parameters p;
    p.real(0, 0, 0);
    for (int i = 1; i < d; ++i) p.real(0, -6, 6);

    // [予測] 差が0なら勝率は1/2、差が log(3) なら3/4。ロジットのまま返す。
    auto predict = [](const Match& m, const McmcState& s) {
        return s.real[m[0]] - s.real[m[1]];
    };

    // [採点] 一方的な戦績で極端な強さを推定しないよう、非固定の強さに事前項を置く。
    auto prior = [](const McmcState& s) {
        double e = 0;
        for (std::size_t i = 1; i < s.real.size(); ++i) {
            e += S::gaussian_loss(s.real[i], 0, 2);
        }
        return e;
    };
    auto model = S::make_observation_model(std::move(rows), predict, S::BernoulliLogit{}, prior);
    S::Param opt;
    opt.warmup_steps = 4'000;  // この小例用。人数や対戦数を増やすときは再調整する。
    auto fit = S::make_numeric_session(p, std::move(model), opt);

    // [出力] 一試合の勝率を各状態で求めた後に平均。対戦相手だけ替えても使える。
    // [予算] 出力1件につき再探索せず、一つの標本から必要な全対戦の確率を計算できる。
    const auto r = fit.sample(S::Budget::for_steps(84'000), [&](const McmcState& s) {
        return fit.model().mean_prediction(query, s);
    });
    if (!r.summary.mean()) {
        std::cout << "NO_SAMPLES\n";
        return 0;
    }
    std::cout << std::setprecision(10) << *r.summary.mean() << '\n';
}
```

**入力例**

```text
3 8
1 0 1
1 0 1
1 0 1
1 0 0
2 0 0
2 0 0
2 0 0
2 0 1
1 2
```

**出力例**

```text
0.807028425
```

**読み方**　選手0に対して選手1は3勝1敗、選手2は1勝3敗です。入力例の事前分布を使うと、選手1が選手2に勝つ予測確率は約0.81です。強さ全体に同じ値を足しても勝率が変わらないため、選手0の強さを固定しました。対戦のない組を別々のグループ間で予測する場合、グループ間の差には事前知識が強く効きます。

**似た問題**　全員の順列そのものが欲しければS22。

### S25. 三択の対戦履歴から相手の次の選択確率を読む

**使う機能**　独自のRow、`predict`、`loss`

**問題**　各ターンに候補ごとの魅力度が分かります。相手は魅力度 $x_ {j}$ に対して $\exp(\beta x_ {j})$ に比例する確率で一つ選びます。相手の傾向 $\beta$ を推定し、次の三択での選択確率を出します。

**入力**　`N`、N行の `x0 x1 x2 chosen`、次の候補の魅力度三つです。選択番号は0〜2で、係数は0〜5とします。

**出力**　係数と次の3候補の選択確率です。

**コード**　`sample_25_v17.cpp`

```cpp
// 相手が三つの候補から選んだ履歴を使い、次に選ぶ番号を予測する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Scores = std::array<double, 3>;
    struct Row { Scores input; int chosen; };

    // [入力] 各行に候補ごとの魅力度と実際の選択。選択番号は0始まり。
    int n;
    if (!(std::cin >> n)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) {
        for (auto& x : r.input) std::cin >> x;
        std::cin >> r.chosen;
    }
    Scores query;
    for (auto& x : query) std::cin >> x;

    // [状態] 魅力度の差にどれほど敏感かを一つの非負係数で表す。
    S::Parameters p;
    const auto beta = p.real(1, 0, 5);
    auto predict = [beta](const Scores& scores, const McmcState& s) {
        // 最大値を引いてから指数化する。返すのは各選択肢の対数確率。
        const double top = *std::max_element(scores.begin(), scores.end());
        Scores logp{};
        double sum = 0;
        for (std::size_t j = 0; j < logp.size(); ++j) {
            logp[j] = s.real[beta] * (scores[j] - top);
            sum += std::exp(logp[j]);
        }
        const double log_sum = std::log(sum);
        for (auto& x : logp) x -= log_sum;
        return logp;
    };
    // [採点] 選ばれた一つの対数確率だけを見る。三つの独立な成否として数えない。
    auto loss = [](const McmcState&, const Row& r, const Scores& logp) {
        return -logp[r.chosen];
    };
    auto model = S::make_observation_model(std::move(rows), predict, loss);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(40'000));
    if (!r.state) return 1;

    // [出力] 推定した係数で各候補の確率を計算する。配点がある場合はここで期待値に変換。
    const auto logp = predict(query, *r.state);
    std::cout << r.state->real[beta];
    for (double v : logp) std::cout << ' ' << std::exp(v);
    std::cout << '\n';
}
```

**入力例**

```text
6
1 0 0 0
0 1 0 1
0 0 1 2
1 0 0 0
1 0 0 1
0 1 0 0
0 1 0
```

**出力例**

```text
1.3863 0.166667 0.666667 0.166667
```

**読み方**　例では6回中4回、他より1だけ高い候補が選ばれています。 $e^{\beta}/(e^{\beta}+2)=4/6$ を解くと $\beta=\log 4$ です。新しい候補の確率は順に約0.167、0.667、0.167です。選択肢が増えたら `Scores` の長さと入力形式を変更します。

**似た問題**　二者の勝敗ならS34。

### S10. 観測時間の違う発生件数から単位時間の率を求める

**使う機能**　`PoissonLogMean`、`mean_prediction`

**問題**　観測期間ごとに一定の率で事象が起きるとします。単位時間の平均発生件数を $\exp(u)$、観測時間を $t$ とし、この間に観測する件数を平均 $t\exp(u)$ のポアソン分布で表します。

**入力**　`N`、N行の `time count`、予測したい時間 `q`。時間は正、件数は非負整数です。

**出力**　単位時間の推定発生件数と、時間 `q` の間の平均件数です。

**コード**　`sample_10_v17.cpp`

```cpp
// 時間の幅が違う件数データ
// 観測時間を秒から分に替えたら、予測先 q と発生率の単位もそろえる。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>; // 状態には対数発生率を一つ持つ。
    using Row = S::Observation<double>; // inputが観測時間、valueが件数。

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }
    // scaleはPoisson損失では使わず、weight=1を利用。
    std::vector<Row> rows(n);
    // 時間は正。
    for (auto& r : rows) {
        std::cin >> r.input >> r.value;
        assert(r.input > 0);
    }

    double q;
    std::cin >> q;
    assert(q > 0);

    S::Parameters p; // 発生率そのものではなく対数を登録。
    // 発生率はexp(-5)〜exp(5)、初期値はexp(0)=1。
    const auto u = p.real(0, -5, 5);

    // [予測] log(発生率×観測時間) を返す。露出量が面積などなら time をその正の量に替える。
    auto predict = [=](double time, const McmcState& s) {
        return s.real[u] + std::log(time);
    };

    // 件数に合う損失。
    auto session = S::make_numeric_session(
        p, S::make_observation_model(rows, predict, S::PoissonLogMean{}));

    // 一つの未知数を探索。
    const auto r = session.solve(S::Budget::for_steps(30'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // 単位時間の発生率。
    std::cout << std::setprecision(10) << std::exp(r.state->real[u]) << ' ';

    // 生の対数予測ではなく平均件数を使う。
    std::cout << session.model().mean_prediction(q, *r.state) << '\n';
}
```

**入力例**

```text
3
1 2
2 4
3 6
5
```

**出力例**

```text
1.999999938 9.99999969
```

**読み方**　合計6単位時間で12件なので、単位時間当たり約2件、5単位時間なら約10件です。`PoissonLogMean` へ渡す値は `u + log(time)` です。この値をそのまま件数として表示しないようにします。

**似た問題**　試行回数が決まった成否ならS28。

### S24. 表示が上限で止まる測定器から本当の倍率を求める

**使う機能**　`gaussian_loss`、独自のloss

**問題**　測定器は平均 $ax$ の値に正規誤差を加え、上限以上の測定を一律に「上限到達」と記録します。クリップされる前の平均を別の入力で知りたいとします。

**入力**　`N cap query` とN行の `x value sigma capped`。正の尺度 `sigma`、上限到達なら1、それ以外なら0を渡します。上限到達行の `value` には仮の数を入れられます。倍率は0〜10です。

**出力**　倍率と、指定した入力に対する上限処理前の平均です。

**コード**　`sample_24_v17.cpp`

```cpp
// 測定器が上限以上をすべて同じ値で表示する。飽和した行も使って倍率を推定する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    struct Row { double input, value, sigma; int capped; };
    int n;
    double cap, query;
    if (!(std::cin >> n >> cap >> query)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) std::cin >> r.input >> r.value >> r.sigma >> r.capped;

    // [状態] 飽和する前の測定値は、平均 a*x の正規分布とする。
    S::Parameters p;
    const auto a = p.real(1, 0, 10);
    auto predict = [a](double x, const McmcState& s) { return s.real[a] * x; };

    // [採点] 飽和行では上限を超えた確率を使う。value の具体的な数値は無視する。
    auto loss = [cap](const McmcState&, const Row& r, double mu) {
        if (!r.capped) return S::gaussian_loss(r.value, mu, r.sigma);
        const double z = (cap - mu) / r.sigma;
        const double prob = 0.5 * std::erfc(z / std::sqrt(2.0));
        if (prob == 0) return std::numeric_limits<double>::infinity();
        return -std::log(prob);
    };

    // [探索] 裾の確率が数値上0にならないよう、初期倍率と単位を調整する。
    auto model = S::make_observation_model(std::move(rows), predict, loss);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(40'000));
    if (!r.state) return 1;
    // [出力] クリップ前の平均を推定する。画面上の表示の期待値とは区別する。
    std::cout << r.state->real[a] << ' ' << predict(query, *r.state) << '\n';
}
```

**入力例**

```text
4 5 4
1 2 0.5 0
2 4 0.5 0
4 5 0.5 1
5 5 0.5 1
```

**出力例**

```text
2 8
```

**読み方**　入力1、2で表示は2、4です。入力4の行から分かるのは「測定値が5以上」という情報だけです。この行を5ちょうどとして採点すると、倍率を過小に推定しやすくなります。上限を超える確率を使うと推定倍率は約2、上限処理前の予測は約8です。極端に小さい裾確率で `erfc` が0になる範囲では近似が必要です。全件が上限に達していると、倍率の上側を絞りにくくなります。

**似た問題**　誤差が加わる前の応答自体が飽和するならS04。

### S32. 温度と警報の履歴から、共通のずれを推定する

**使う機能**　`gaussian_loss`、`bernoulli_loss`、`prediction`

**問題**　装置の読み $x$ に補正 $b$ を加えた $T=x+b$ が実際の温度だと仮定します。別の温度計で確認した値と、警報が鳴ったかだけが分かる記録があります。警報が鳴る確率は $1/(1+\exp(-(T-20)))$ です。同じ補正を二種類のデータで推定します。

**入力**　`N query` の後にN行の `reading kind value scale`。`kind=0` なら `value` は温度、`scale` は正の標準偏差。`kind=1` なら `value` は警報の有無を表す0または1で、未使用の `scale` には1を入れます。

**出力**　補正、`query` に対応する温度、そこでの警報確率です。

**コード**　`sample_32_v17.cpp`

```cpp
// 連続値と二値の両方で補正値を求める
// 観測種別を増やすときは predict の返す単位と loss の受け取り方をセットで増やす。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    struct Input {
        double reading;
        int kind; // 0 は温度、1 は警報
    };
    using Row = S::Observation<Input>;
    int n;
    double query;
    if (!(std::cin >> n >> query)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) {
        std::cin >> r.input.reading >> r.input.kind >> r.value >> r.scale;
    }

    // [状態] 初期値と上下限を問題に合わせる。登録時の添字で結果を読む。
    S::Parameters p;
    const auto bias = p.real(0, -5, 5);

    // [予測] 二種類の測定は共通の bias に依存。二値の行には確率そのものを返す。
    auto predict = [bias](const Input& x, const McmcState& s) {
        const double temperature = x.reading + s.real[bias];
        if (x.kind == 0) return temperature;
        return S::BernoulliLogit::mean(temperature - 20.0);
    };

    // [採点] kind=0 は温度と尺度、kind=1 は成功確率を直接渡す。事前項を足すなら行の外で一度だけ。
    auto loss = [](const McmcState&, const Row& r, double predicted) {
        if (r.input.kind == 0) {
            return S::gaussian_loss(r.value, predicted, r.scale);
        }
        return S::bernoulli_loss(r.value, predicted);
    };

    auto model = S::make_observation_model(std::move(rows), predict, loss);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(50'000));
    if (!r.state) return 1;

    // 独自の予測関数は、行の種類に応じて温度または確率を直接返す。
    const double t = fit.model().prediction(Input{query, 0}, *r.state);
    const double prob = fit.model().prediction(Input{query, 1}, *r.state);
    std::cout << r.state->real[bias] << ' ' << t << ' ' << prob << '\n';
}
```

**入力例**

```text
4 20
17 0 19 0.5
19 0 21 0.5
17 1 0 1
19 1 1 1
```

**出力例**

```text
2 22 0.880797
```

**読み方**　補正は約2、読み20に対する温度は約22です。警報確率は $1/(1+\exp(-2))$ で約0.881になります。独自の `predict` は行の種類によって温度または確率を返すため、ここでは `prediction` をそのまま使います。

**適用条件**　温度と警報が、仮定した温度の下で別々に得た情報であることを想定しています。既に登録済みの実測温度を単にしきい値で区切った結果なら、同じ測定を二重に採点することになります。

**似た問題**　相関のある二つの実数ならS11。

## 3　欠測・相関・シミュレーション

### S11. 二つの出力の片方が欠け、測定誤差に相関がある

**使う機能**　独自のRow、`loss`、`gaussian_loss`

**問題**　一つの入力 $t$ から二つの表示 $at+b_ {x}$、 $at+b_ {y}$ が得られます。両方測れた場合には誤差の相関0.3を、片方しか測れない場合にはその軸だけの正規損失を使います。各軸の標準偏差は0.2です。

**入力**　`N` とN行の `t hasX x hasY y`。`hasX` と `hasY` は0または1です。欠測側にも仮の数を入力し、フラグ0で無視します。

**出力**　共通の倍率と二つの切片です。

**コード**　`sample_11_v17.cpp`

```cpp
// 欠測と相関が同時にある二出力
// 出力ごとに測定精度が違うなら、二軸の標準化、対数項、一軸だけの採点を全て替える。
#include "mcmc_estimator_v17.hpp"

// 独自観測でもinputというメンバーを用意する。
struct Row {
    double input;
    std::array<std::optional<double>, 2> value;
};

int main() {
    using S = McmcEstimator<>; // 予測の戻り値は独自損失で配列として扱える。

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    std::vector<Row> rows(n);
    for (auto& r : rows) {
        int hx, hy;
        double x, y;
        std::cin >> r.input >> hx >> x >> hy >> y;
        if (hx) {
            r.value[0] = x;
        }

        if (hy) {
            r.value[1] = y;
        }
    }

    S::Parameters p; // 共有倍率と二方向のずれ。
    const auto a = p.real(0, -10, 10); // aの範囲。
    const auto bx = p.real(0, -10, 10); // 横のずれ。
    const auto by = p.real(0, -10, 10); // 縦のずれ。

    // 二成分を返す。
    auto predict = [=](double x, const McmcState& s) {
        return std::array<double, 2>{s.real[a] * x + s.real[bx],
                                     s.real[a] * x + s.real[by]};
    };

    // 配列と欠測を解釈する独自損失。
    auto loss = [](const McmcState&, const Row& row, const std::array<double, 2>& y) {
        // [採点] sigma は正、rho は -1 と1の間。両方の軸が測れた行だけ相関を使う。
        const double sigma = 0.2, rho = 0.3;
        if (row.value[0] && row.value[1]) {
            const double x = (*row.value[0] - y[0]) / sigma,
                         z = (*row.value[1] - y[1]) / sigma;
            return (x * x - 2 * rho * x * z + z * z) / (2 * (1 - rho * rho))
                   + 2 * std::log(sigma) + 0.5 * std::log(1 - rho * rho);
        }

        double e = 0;
        // 一成分ならその周辺誤差だけ。
        for (int j = 0; j < 2; ++j) {
            if (row.value[j]) {
                e += S::gaussian_loss(*row.value[j], y[j], sigma);
            }
        }

        return e; // 両方欠測なら0。どの候補も同じ欠測の扱いにする。
    };

    // 標準Gaussianではなく独自損失を渡す。
    auto session =
        S::make_numeric_session(p, S::make_observation_model(rows, predict, loss));

    // 共有する係数を同時に探す。
    const auto r = session.solve(S::Budget::for_steps(100'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }
    for (auto j : {a, bx, by}) {
        std::cout << std::setprecision(10) << r.state->real[j] << ' ';
    }

    std::cout << '\n';
}
```

**入力例**

```text
5
0 1 1 1 -1
1 1 3 1 1
2 1 5 0 0
3 0 0 1 5
4 1 9 1 7
```

**出力例**

```text
1.999973803 0.9999537579 -1.000144125
```

**読み方**　推定した式はほぼ $2t+1$ と $2t-1$ です。3件目で測れていない縦の値を0として採点していないことを確認できます。二成分を測れた行の標準化残差を $u,v$、相関係数を $\rho=0.3$ とすると、二乗項は $(u^2-2\rho uv+v^2)/(2(1-\rho^2))$ です。相関を使うのは二成分とも測れたときです。

**似た問題**　時間をまたぐ誤差ならS19。

### S19. 直前の誤差が次の測定にも残る時系列

**使う機能**　`operator()`、`make_numeric_session`

**問題**　一次式を測るときに誤差の40%が次の時刻へ残り、新たに加わる誤差の標準偏差は0.2だとします。残差を $r_ {i}$ とすると、2件目以降の予測しきれない誤差は $r_ {i}-0.4r_ {i-1}$ です。

**入力**　1以上の `N` と、時刻順にN行の `x y`。観測間隔は等しいとします。

**出力**　傾きと切片です。

**コード**　`sample_19_v17.cpp`

```cpp
// 直前の誤差に依存する時系列を採点
// 履歴の先頭の分布と二件目以降の条件付き分布をセットで変更する。
#include "mcmc_estimator_v17.hpp"
using S = McmcEstimator<>; // 全体評価も通常の数値Sessionへ渡せる。

struct Point {
    double x, y;
};

struct Model {
    std::vector<Point> rows;

    // 状態一つに対する目的関数全体を返す。
    double operator()(const McmcState& s) const {
        // [採点] rho は -1 と1の間。sigma は新しく加わる揺れの標準偏差。時間順は保つ。
        const double rho = 0.4, sigma = 0.2;
        double energy = 0, previous = 0;
        for (std::size_t i = 0; i < rows.size(); ++i) {
            // realの0番が傾きa、1番が切片b。
            const double e = rows[i].y - (s.real[0] * rows[i].x + s.real[1]);
            // 初回は定常分布の尺度。
            energy += S::gaussian_loss(
                e, i ? rho * previous : 0, i ? sigma : sigma / std::sqrt(1 - rho * rho));
            previous = e;
        }

        return energy;
    }
};

int main() {
    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    assert(n > 0);
    Model model;
    model.rows.resize(n);
    for (auto& r : model.rows) {
        std::cin >> r.x >> r.y;
    }

    S::Parameters p; // Modelが読む添字と同じ順に登録。
    p.real(0, -10, 10); // real[0]にa。
    p.real(0, -10, 10); // real[1]にb。

    // make_observation_modelを介さず全体評価を渡す。
    auto session = S::make_numeric_session(p, std::move(model));

    // 一評価で全行を処理する点に注意。
    const auto r = session.solve(S::Budget::for_steps(80'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // 傾きaと切片bを出力。
    std::cout << std::setprecision(10) << r.state->real[0] << ' ' << r.state->real[1]
              << '\n';
}
```

**入力例**

```text
4
0 1
1 3
2 5
3 7
```

**出力例**

```text
1.999955909 1.000178525
```

**読み方**　最初の測定だけは、定常状態を仮定した標準偏差 $0.2/\sqrt{1-0.4^2}$ で採点します。観測の順序で採点が変わるため、入力値の昇順に並べ替えません。各候補を評価するたびに直前の残差を初期化します。

**似た問題**　同じ時刻の成分間に相関があるならS11。

### S12. 機械への到着時刻と仕事量から処理速度を推定する

**使う機能**　`Observation`、`predict`

**問題**　二台の機械には処理待ちの列があります。各仕事の処理開始時刻は、到着と直前の仕事の終了のうち遅い方です。各機械が空の状態から始め、全仕事が終わるまでの時刻を測定します。

**入力**　最初に測定回数 `N`。一回の測定は仕事数 `K`、K行の `machine arrival work`、最後に全体の終了時刻です。機械IDは0か1で、仕事は機械ごとの処理順に並べます。時刻と仕事量は非負です。

**出力**　機械0、機械1の推定速度を順に並べます。

**コード**　`sample_12_v17.cpp`

```cpp
// 二台の処理の終了時刻をシミュレーション
// 機械数を増やすなら速度の登録数、ready の長さ、最後の最大値の計算も合わせる。
#include "mcmc_estimator_v17.hpp"

struct Job {
    int machine;
    double arrival, work;
};

int main() {
    using S = McmcEstimator<>; // 状態に機械ごとの速度を持つ。
    // 一行のinputに仕事列を丸ごと持てる。
    using Row = S::Observation<std::vector<Job>>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    std::vector<Row> rows(n); // 観測された最終完了時刻をvalueへ格納。
    // 既知の仕事列と結果。
    for (auto& r : rows) {
        int k;
        std::cin >> k;
        r.input.resize(k);
        for (auto& j : r.input) {
            std::cin >> j.machine >> j.arrival >> j.work;
        }

        std::cin >> r.value;
    }

    S::Parameters p; // 速度は0を許さない。
    p.real(1, 0.2, 6); // machine=0の速度、初期値1。
    p.real(1, 0.2, 6); // machine=1の速度、初期値1。

    // [予測] 一行は独立した一実験。待ち行列を行間で引き継ぐ問題では一連の仕事を一行にまとめる。
    auto predict = [](const std::vector<Job>& jobs, const McmcState& s) {
        std::array<double, 2> ready{};
        // 候補速度で所要時間を計算。
        for (const auto& j : jobs) {
            ready[j.machine] =
                std::max(ready[j.machine], j.arrival) + j.work / s.real[j.machine];
        }

        return std::max(ready[0], ready[1]);
    };

    // シミュレータも通常の予測関数として接続。
    auto session = S::make_numeric_session(p, S::make_observation_model(rows, predict));

    // 再現計算の重さに合わせて実問題では時間予算も使う。
    const auto r = session.solve(S::Budget::for_steps(80'000));
    // 最良候補確認。
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // 二台の推定速度。
    std::cout << std::setprecision(10) << r.state->real[0] << ' ' << r.state->real[1]
              << '\n';
}
```

**入力例**

```text
4
1
0 0 4
2
1
1 0 6
2
2
0 0 2
0 0 4
3
2
1 0 3
1 0 6
3
```

**出力例**

```text
2.000565217 2.999918516
```

**読み方**　最初の測定は機械0で仕事量4を時刻0から2までに処理しています。速度は約2です。別の測定では機械1が仕事量6を2で処理するため約3です。二台の終了時刻の大きい方だけを見る測定では、いつも先に終わる機械の速度を区別しにくくなります。

**似た問題**　経路の距離も訂正されるならS14。

### S18. 壁で反射する物体の未来位置を当てる

**使う機能**　`initial`、`restart`、`solve_view`、`best`

**問題**　幅が一定の直線上で、物体が時刻0に右向きに動き始め、端に着くたびに速度の向きだけが反転します。未知の初期位置と速さを求め、指定した時刻の位置を予測します。壁に何回当たったかは観測できません。

**入力**　`N width query` とN行の `時刻 位置 標準偏差`。幅と標準偏差は正、時刻は非負、速さは0〜6です。

**出力**　初期位置、速さ、予測位置です。

**コード**　`sample_18_v17.cpp`

```cpp
// 左右の壁で折り返す物体を観測し、初期位置と速さから未来の位置を予測する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;
    int n;
    double width, query;
    if (!(std::cin >> n >> width >> query)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) std::cin >> r.input >> r.value >> r.scale;

    // [状態] 左端0、右端width。時刻0では右向き。速度の上限は観測間隔に合わせる。
    S::Parameters p;
    const auto x = p.real(width / 2, 0, width);
    const auto v = p.real(1, 0, 6);
    auto predict = [=](double t, const McmcState& s) {
        // 往復幅で折り返すので、壁に何回ぶつかっても一回の式で計算できる。
        const double z = std::fmod(s.real[x] + s.real[v] * t, 2 * width);
        return width - std::abs(width - z);
    };

    // [探索] 通過した壁の回数により複数の解があり得る。速度の開始点を四つに散らす。
    auto model = S::make_observation_model(std::move(rows), predict);
    auto fit = S::make_numeric_session(p, std::move(model));
    std::vector<McmcState> starts(4, p.initial());
    for (std::size_t j = 0; j < starts.size(); ++j) {
        starts[j].real[v] = 0.75 + 1.5 * static_cast<double>(j);
    }
    fit.restart(std::move(starts));  // 配列の長さが鎖数になる。
    const auto report = fit.solve_view(S::Budget::for_steps(160'000));
    if (!report.has_estimate) return 1;

    // [出力] 解を一組選ぶ。次の実行までに状態から必要な値を取り出す。
    const auto& s = *fit.best().state;
    std::cout << s.real[x] << ' ' << s.real[v] << ' ' << predict(query, s) << '\n';
}
```

**入力例**

```text
6 10 9
0 2 0.1
1 5 0.1
2 8 0.1
3 9 0.1
5 3 0.1
7 3 0.1
```

**出力例**

```text
1.99996 3.00001 9.00002
```

**読み方**　幅10、初期位置2、速さ3なら、時刻9に壁がないとした座標は29です。往復幅20で割った余りは9なので予測は9です。観測時刻が粗いと、壁に当たった回数の違う候補が似た測定値を返します。異なる速さで開始し、必要なら観測時刻を増やして確かめます。

**似た問題**　周期が既知の滑らかな変化ならS36。

## 4　更新がある問題と対話形式

### S13. 注文履歴から単価と基本料金を毎日推定する

**使う機能**　`add_observations`、`replace_observations`、`retain_last`

**問題**　注文量 $x$ に対する料金 $y$ を、単価 $a$ と基本料金 $b$ を使って $ax+b$ と近似します。日ごとに新しい注文の記録が届きます。途中では観測を追加し、最後に訂正後の一覧を受け取ってから直近の行だけを使います。

**入力**　`turns keep` に続いて、各ターンの新着件数とその件数分の `x y`。新着件数は各回1以上です。全ターン後に訂正後の総件数とその件数分の `x y` を与えます。`keep` は最後に残す非負の件数です。

**出力**　各ターンの `a b` と、最後の訂正と削除を反映した同形式の一行です。

**コード**　`sample_13_v17.cpp`

```cpp
// 毎日推定した単価と基本料金を答え、記録の訂正後は直近の注文で見積もり直す
// 毎回直近 k 行だけを使う場合は retain_last をターン内の追加直後へ移す。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>; // 同じSessionを全ターンで再利用する。
    using Row = S::Observation<double>; // 入力xと観測y。
    int turns, keep;
    if (!(std::cin >> turns >> keep)) {
        return 1;
    }

    S::Parameters p; // 未知のa,bを一度だけ登録。
    const auto a = p.real(0, -10, 10); // aの初期値と範囲。
    const auto b = p.real(0, -10, 10); // bの初期値と範囲。

    // 全ターンで同じ意味の係数。
    auto predict = [=](double x, const McmcState& s) {
        return s.real[a] * x + s.real[b];
    };

    // 空の観測から開始。
    auto session =
        S::make_numeric_session(p, S::make_observation_model(std::vector<Row>{}, predict));
    for (int turn = 0; turn < turns; ++turn) {
        int n;
        std::cin >> n;
        assert(n > 0);
        std::vector<Row> batch(n); // 今回新たに得た観測だけを入れる。
        // x,yを設定。
        for (auto& row : batch) {
            std::cin >> row.input >> row.value;
        }

        // [更新] 新着分だけを一度登録。時間切れの続きでは再登録せず solve のみ呼ぶ。
        session.add_observations(std::move(batch));

        // 既存候補を現在の観測で再評価して継続。
        const auto r = session.solve(S::Budget::for_steps(40'000));
        // 更新直後は候補が一時的に空でもよい。
        if (!r.state) {
            // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
            std::cout << "NO_ESTIMATE\n";
            return 0;
        }

        // ターンの推定値を送る。
        std::cout << std::setprecision(10) << r.state->real[a] << ' ' << r.state->real[b]
                  << std::endl;
    }

    int n;
    std::cin >> n;
    std::vector<Row> corrected(n); // 追加分でなく、訂正後に残す全観測。
    // 正しい値を読み直す。
    for (auto& row : corrected) {
        std::cin >> row.input >> row.value;
    }
    // 既存の全行を置換し、古い評価を無効化。
    session.replace_observations(std::move(corrected));
    // 最後のkeep件だけを保持。候補を捨てて最初から作り直す必要はない。
    session.retain_last(keep);

    // 二つの変更をまとめて再評価。
    const auto r = session.solve(S::Budget::for_steps(60'000));
    if (!r.state) {
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // 直近の記録だけを使った最終回答。
    std::cout << r.state->real[a] << ' ' << r.state->real[b] << '\n';
}
```

**入力例**

```text
3 3
2
0 1
1 3
1
2 5
1
3 7
4
0 2
1 4
2 6
3 8
```

**出力例**

```text
1.999929273 1.00055921
1.999504922 1.000258924
1.999923917 1.000408467
2.000107071 1.999712399
```

**読み方**　入力例で使う行数は2、3、4と増え、最後に3になります。途中の3ターンは $2x+1$ に合い、訂正後は $2x+2$ に合います。`retain_last` を呼ぶのは訂正後の一度だけです。対話問題で毎ターン直近だけ残すなら、追加後、推定前の位置へ移します。

**似た問題**　毎ターン時間制限があるならS33。

### S14. 道路の登録距離を訂正して所要時間を予測する

**使う機能**　`make_context_model`、`context`、`update_model`

**問題**　所要時間を「経路長×共通係数」で近似します。既知の道路長の登録ミスが見つかったため、全測定に正しい距離を適用します。

**入力**　次の順に与えます。

1. 辺数 `D`、続いてD本の距離。IDは0からD−1です。
2. 観測件数 `N`、続いて各行に通った辺数 `K`、K個の辺ID、測定時間を与えます。
3. 訂正する辺のIDと正しい長さを与えます。
4. 予測先の経路の辺数と、その個数の辺IDを与えます。

**出力**　共通係数と予測先の所要時間です。

**コード**　`sample_14_v17.cpp`

```cpp
// 経路全体が共有する地図の訂正
// 過去にも遡る訂正は update_model。時刻ごとに違う距離は観測行に当時の値を保存する。
#include "mcmc_estimator_v17.hpp"

struct Map {
    std::vector<double> length;
};

int main() {
    using S = McmcEstimator<>; // Contextのある観測モデルを利用。
    using Row = S::Observation<std::vector<int>>; // inputは経路上の道路ID列。
    int d;
    if (!(std::cin >> d)) {
        return 1;
    }

    Map map;
    map.length.resize(d);
    for (auto& x : map.length) {
        std::cin >> x;
    }

    int n;
    std::cin >> n;
    std::vector<Row> rows(n); // 各経路の観測時間。
    // 距離ではなくIDを保存。
    for (auto& row : rows) {
        int k;
        std::cin >> k;
        row.input.resize(k);
        for (int& id : row.input) {
            std::cin >> id;
        }

        std::cin >> row.value;
    }

    int id;
    double length;
    std::cin >> id >> length;
    int k;
    std::cin >> k;
    std::vector<int> query(k);
    for (int& v : query) {
        std::cin >> v;
    }

    S::Parameters p; // 距離あたりの時間は正とする。
    const auto a = p.real(1, 0.1, 10); // 初期値1、下限0.1、上限10。

    // Context、入力、状態の順。
    auto predict = [=](const Map& c, const std::vector<int>& route, const McmcState& s) {
        double distance = 0;
        for (int v : route) {
            distance += c.length[v];
        }

        return distance * s.real[a]; // 候補aで時間を再現。
    };

    // 地図も値として所有。
    auto model = S::make_context_model(rows, std::move(map), predict);

    // 観測・地図・候補をまとめて管理。
    auto session = S::make_numeric_session(p, std::move(model));
    // 訂正前に一度推定した状況を再現。
    session.solve(S::Budget::for_steps(20'000));

    // [更新] map は既にモデルの所有物。編集後には次の実行予算で全候補が再評価される。
    session.update_model([&](auto& m) {
        m.context().length[id] = length;
    });

    // 以前の候補を訂正後の地図で再評価。
    const auto r = session.solve(S::Budget::for_steps(30'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }

    // [出力] この係数で指定された経路の所要時間を予測する。
    std::cout << std::setprecision(10) << r.state->real[a] << ' '
              << session.model().prediction(query, *r.state) << '\n';
}
```

**入力例**

```text
2
2 3
2
1 0 4
1 1 8
1 4
2 0 1
```

**出力例**

```text
2.000005516 12.0000331
```

**読み方**　辺1の距離は3から4になります。距離2で時間4、距離4で時間8なので、距離1当たりの時間は約2です。二辺を通る経路では約12になります。`context()` を書き換えるのは `update_model` の中です。

**似た問題**　測定記録そのものの訂正ならS13。

### S33. 測定を一件受け取るたびに、時間内に表示を予測する

**使う機能**　`add_observations`、`until`、`solve_view`、`best`

**問題**　装置の倍率と切片は全ターンで共通です。新しい一件の測定を反映し、指定された入力での表示をターンごとに一つ返します。計算が間に合わなくても回答が必要です。

**入力**　`turns us`、各ターンに `測定時の入力 実測値 予測先`。`us` は入力受領後に割り当てた非負のマイクロ秒数です。各測定の標準偏差は0.5です。

**出力**　各ターンに予測値を一つ出し、出力をフラッシュします。

**コード**　`sample_33_v17.cpp`

```cpp
// 制限時間のあるターン制で状態を持ち越す
// 応答用の余裕、1ターンの試行上限、予算切れでも合法な予備の答えを自分の問題に合わせる。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;

    // [入力] 毎回1件観測する。先頭行の us は1ターン当たりの時間枠。
    int turns;
    std::int64_t us;
    if (!(std::cin >> turns >> us)) return 1;

    // [状態] ターンをまたいで一定の傾きと切片。範囲は入力 x の単位に合わせる。
    S::Parameters p;
    const auto a = p.real(0, -10, 10);
    const auto b = p.real(0, -10, 10);
    auto predict = [a, b](double x, const McmcState& s) {
        return s.real[a] * x + s.real[b];
    };

    // [継続] 空の観測列から一度だけ構築。既定の正規損失を使う。
    auto model = S::make_observation_model(std::vector<Row>{}, predict);

    // [構築] この行がループ内にあると履歴が消える。登録する係数の意味は全ターン共通。
    auto fit = S::make_numeric_session(p, std::move(model));

    // この例では、予測が間に合わないときは初期値または直近の係数を使える。
    // best() のポインタは保存せず、必要な値を所有する。
    McmcState fallback = p.initial();
    for (int t = 0; t < turns; ++t) {
        Row row;
        double query;
        std::cin >> row.input >> row.value >> query;
        row.scale = 0.5;

        // [予算] この入力を受け取った後から時間を計る。出力用に1msを残す。
        const auto end = S::Clock::now()
            + std::chrono::microseconds(std::max<std::int64_t>(0, us - 1000));
        fit.add_observations({row});  // 過去の行を重ねて登録しない。
        const auto report = fit.solve_view(S::Budget::until(end, 10'000));

        // 同期途中でも現行の有限候補が得られたら採用できる。なければ前の値を使う。
        if (report.has_estimate) fallback = *fit.best().state;
        const double answer = predict(query, fallback);
        // [出力] 対話形式を想定して都度フラッシュ。
        std::cout << std::setprecision(10) << answer << '\n' << std::flush;
    }
}
```

**入力例**

```text
3 500000
0 1 0
1 3 2
2 5 3
```

**出力例**

```text
0.9999438747
4.992488017
6.989666929
```

**読み方**　初回の入力0から切片が1付近と分かり、入力1の観測が加わって傾きが2付近と分かります。3件目までの予測は約1、5、7です。初回から時間枠を0にした入力では、予備の係数が両方0なので毎回0を返します。この例では任意の実数を答えにできます。整数や範囲の制約があるなら、間に合わなかったときも提出できる予備の答えを先に用意します。出力用の1ミリ秒は例であり、期限の超過を必ず防げる値とは限りません。

**似た問題**　時間枠の決め方はA06、期限での中断はA13。

## 5　制約・組合せ・部分観測からの復元

### S20. 端子の電圧差から各端子の電圧を復元する

**使う機能**　`operator()`、`candidate`

**問題**　二端子の電圧差だけを測れます。すべての電圧に同じ定数を足しても差は同じなので、端子0の電圧を0に固定します。ほかの端子は区間 $[-5,5]$ を動きます。測定誤差の標準偏差は0.1です。

**入力**　`D N` に続いて、N行の `a b difference`。端子数は1以上です。`a` と `b` は異なる端子番号で、差はaの電圧からbの電圧を引いた値です。各端子の電圧を一意に決めるには、測定した組をたどって全端子が端子0につながるようにします。

**出力**　端子番号順の電圧です。

**コード**　`sample_20_v17.cpp`

```cpp
// 変化した端子に接続する観測だけ再計算
// 独自の関係に替える場合は全体評価、term、影響する行のリストを同時に変更する。
#include "mcmc_estimator_v17.hpp"
using S = McmcEstimator<>; // 標準状態のrealに端子電圧を並べる。

struct Model {
    struct Row {
        int a, b;
        double difference;
    };

    std::vector<Row> rows;
    std::vector<std::vector<std::size_t>> incident;

    double term(std::size_t k, const McmcState& s) const {
        // 差の観測を採点。
        const auto& r = rows[k];
        return S::gaussian_loss(r.difference, s.real[r.a] - s.real[r.b], 0.1);
    }

    // 初期評価や複数変更に必要な全体評価。
    double operator()(const McmcState& s) const {
        double e = 0;
        for (std::size_t k = 0; k < rows.size(); ++k) {
            e += term(k, s);
        }

        return e;
    }

    // [差分] 一座標の変更だけ最適化。変更が複数の場合は全計算とし、戻り値は常に候補の総点。
    double candidate(const McmcState& old, const McmcState& next, double old_energy) const {
        std::optional<std::size_t> changed;
        // 変わった座標を調べる。
        for (std::size_t j = 0; j < next.real.size(); ++j) {
            if (old.real[j] != next.real[j]) {
                // 複数座標なら正しい全体評価へ戻す。
                if (changed) {
                    return (*this)(next);
                }

                changed = j;
            }
        }

        double e = old_energy;
        if (changed) {
            for (auto k : incident[*changed]) {
                e += term(k, next) - term(k, old);
            }
        }
        // 増分だけでなく、新候補の目的関数全体を返す。共有データは変更しない。
        return e;
    }
};

int main() {
    int d, n;
    if (!(std::cin >> d >> n)) {
        return 1;
    }

    assert(d > 0);
    Model model;
    model.rows.resize(n);
    model.incident.resize(d);
    for (std::size_t k = 0; k < model.rows.size(); ++k) {
        auto& r = model.rows[k];
        std::cin >> r.a >> r.b >> r.difference;
        assert(r.a != r.b);
        model.incident[r.a].push_back(k);
        model.incident[r.b].push_back(k);
    }

    S::Parameters p; // 一つの基準を固定して全体の平行移動を防ぐ。
    p.real(0, 0, 0); // real[0]は0に固定。次元には含まれるが提案で動かない。
    // 残る端子の電圧範囲。
    for (int j = 1; j < d; ++j) {
        p.real(0, -5, 5);
    }

    // candidateがあれば試行の評価に利用される。
    auto session = S::make_numeric_session(p, std::move(model));

    // 初期評価は通常のoperator()を使う。
    const auto r = session.solve(S::Budget::for_steps(80'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }
    // 推定電圧の全要素を通常出力。
    for (double x : r.state->real) {
        std::cout << std::setprecision(10) << x << ' ';
    }

    std::cout << '\n';
}
```

**入力例**

```text
4 4
1 0 1
2 1 1
3 2 1
3 0 3
```

**出力例**

```text
0 0.9999116843 1.999991473 2.999843851
```

**読み方**　端子1だけが動くと、入力例で変わるのは1行目と2行目です。`incident[1]` でそれらを列挙し、各行の損失を引き直します。`candidate` の戻り値は、補正を反映した候補の**総評価値**です。変更が複数あれば全行を計算します。変更箇所の検出に端子数分の走査があるので、行数や接続本数によって効果は変わります。

**似た問題**　合計重量から整数の内訳を出すならS27。

### S21. 三材料の割合を、合計1のまま動かす

**使う機能**　`make_session`、`symmetric_move`、`Rng`

**問題**　三つの材料の特性を単独で測った値と、混ぜた後の値が記録されています。混合後の特性が $w_ {1}x_ {1}+w_ {2}x_ {2}+w_ {3}x_ {3}$ と予測できるとき、各割合を推定します。割合はすべて非負で合計が1です。

**入力**　`N` とN行の `x1 x2 x3 y`。末尾の `y` は混合後の実測値で、標準偏差は0.1を使います。

**出力**　三つの割合と、その合計です。デバッグ用には `Mix` の表示方法を定義し、結果全体を標準エラー出力に送ります。

**コード**　`sample_21_v17.cpp`

```cpp
// 三つの割合を合計1に保つ
// 成分数を変えたら Mix と入力列、乱数の上限、初期割合、内積の範囲をそろえる。
#include "mcmc_estimator_v17.hpp"

struct Mix {
    std::array<double, 3> w{1.0 / 3, 1.0 / 3, 1.0 / 3};

    // 独自状態のデバッグ表示。
    friend std::ostream& operator<<(std::ostream& out, const Mix& s) {
        return out << "Mix{" << s.w[0] << ", " << s.w[1] << ", " << s.w[2] << '}';
    }
};

int main() {
    using S = McmcEstimator<Mix>; // 独自状態型をテンプレート引数にする。
    // 三材料の既知特性と混合後の観測。
    using Row = S::Observation<std::array<double, 3>>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    std::vector<Row> rows(n); // 標準観測行は独自Stateでも使える。
    for (auto& r : rows) {
        std::cin >> r.input[0] >> r.input[1] >> r.input[2] >> r.value;
        r.scale = 0.1;
    }

    // 混合後の予測。
    auto predict = [](const std::array<double, 3>& x, const Mix& s) {
        return std::inner_product(x.begin(), x.end(), s.w.begin(), 0.0);
    };

    // 正逆が等確率の提案と宣言。
    auto move =
        S::symmetric_move([](const Mix&, Mix& next, S::Rng& rng, const S::MoveContext&) {
            const int i = rng.integer(3); // 0,1,2から移動元を等確率で選ぶ。
            // 異なる移動先を選ぶ。
            int j;
            do {
                j = rng.integer(3);
            } while (j == i);
            // 正負対称の移動量。幅0.15は問題に合わせて調整。
            // [提案] 大きすぎて棄却ばかりなら幅を小さくする。負の成分を0へ丸めると対称性が崩れる。
            const double amount = 0.15 * rng.normal();
            // nextは既に現状態のコピー。合計を保つ。
            next.w[i] += amount;
            next.w[j] -= amount;
            // 範囲外はfalseで棄却。丸め込みで境界へ押し付けない。
            return next.w[i] >= 0 && next.w[j] >= 0;
        });

    // 独自初期状態と提案を所有。
    auto session = S::make_session(
        std::vector<Mix>{Mix{}}, S::make_observation_model(rows, predict), std::move(move));

    // 実行の流れは標準状態と同じ。
    const auto r = session.solve(S::Budget::for_steps(80'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }
    // 三割合。
    for (double x : r.state->w) {
        std::cout << std::setprecision(10) << x << ' ';
    }

    // 合計が1であることを確認。
    std::cout << std::accumulate(r.state->w.begin(), r.state->w.end(), 0.0) << '\n';
    std::cerr << r << '\n'; // Resultのstate部分にMixのoperator<<が使われる。
}
```

**入力例**

```text
4
1 0 0 0.2
0 1 0 0.3
0 0 1 0.5
1 1 1 1
```

**出力例**

```text
0.2000731515 0.3000849034 0.4998419451 1
```

**読み方**　最初の三行では材料ごとの割合を直接測っているため、0.2、0.3、0.5が目安です。二成分を選んで同じ量だけ足し引きすれば合計を保てます。負の成分が出た場合はその回を棄却します。許される量が出るまで引き直すと、境界付近で正方向と逆方向の確率が変わり得ます。

**似た問題**　当たりの個数を保つならS26。

### S22. 誤りを含む一対比較から全体の順位を求める

**使う機能**　`make_session`、`symmetric_move`

**問題**　各記録は「aがbより先か」に対する回答です。回答が正しい確率を0.9、誤る確率を0.1とし、全記録をよく説明する順列を探します。

**入力**　`D N` とN行の `a b y`。対象は2個以上で、`a` と `b` は異なる対象の番号です。`y` は「aが先」で1、「bが先」で0です。

**出力**　先頭から順に並べた対象の番号です。

**コード**　`sample_22_v17.cpp`

```cpp
// 順列を交換して一対比較を説明する
// 比較の正解率は loss 内で変更し、誤りの確率と足して1にする。
#include "mcmc_estimator_v17.hpp"

struct Order {
    std::vector<int> ids;
};

int main() {
    using S = McmcEstimator<Order>; // 状態は番号の順列。
    // 比較対象の組と0/1の観測。
    using Row = S::Observation<std::array<int, 2>>;
    int d, n;
    if (!(std::cin >> d >> n)) {
        return 1;
    }

    assert(d >= 2);
    std::vector<Row> rows(n); // weightは既定1。
    // a,b,yを読む。
    for (auto& r : rows) {
        std::cin >> r.input[0] >> r.input[1] >> r.value;
    }

    // 候補順序でaが先かを返す。
    auto predict = [](const std::array<int, 2>& pair, const Order& s) {
        return std::find(s.ids.begin(), s.ids.end(), pair[0])
               < std::find(s.ids.begin(), s.ids.end(), pair[1]);
    };

    // [採点] 観測値1は先頭側の対象が先という意味。問題側の大小の向きをここで合わせる。
    auto loss = [](const Order&, const Row& row, bool before) {
        return -std::log(before == (row.value == 1) ? 0.9 : 0.1);
    };

    // 交換の正逆は同じ確率。
    auto move = S::symmetric_move(
        [](const Order&, Order& next, S::Rng& rng, const S::MoveContext&) {
            const int size = static_cast<int>(next.ids.size());
            const int a = rng.integer(size); // 交換する最初の位置。
            // 異なる位置を選ぶ。
            int b;
            do {
                b = rng.integer(size);
            } while (a == b);
            // nextは現状態のコピーなので順列を壊さない。
            std::swap(next.ids[a], next.ids[b]);
            return true;
        });
    Order initial;
    initial.ids.resize(d);
    std::iota(initial.ids.begin(), initial.ids.end(), 0);

    // 独自状態・損失・提案を接続。
    auto session = S::make_session(std::vector<Order>{initial},
                                   S::make_observation_model(rows, predict, loss),
                                   std::move(move));

    // 小例の探索予算。最適性の証明ではない。
    const auto r = session.solve(S::Budget::for_steps(20'000));
    if (!r.state) {
        // [出力] 推定値が空。提出時は問題で許された代替出力に替える。
        std::cout << "NO_ESTIMATE\n";
        return 0;
    }
    // 順序の先頭から出力。
    for (int id : r.state->ids) {
        std::cout << id << ' ';
    }

    std::cout << '\n';
}
```

**入力例**

```text
3 6
2 0 1
0 1 1
2 1 1
2 0 1
0 1 1
1 0 1
```

**出力例**

```text
2 0 1
```

**読み方**　「0が1より先」が二回、「1が0より先」が一回あります。順序 `2 0 1` なら矛盾するのは最後の一回だけです。二位置の交換なら番号の重複や欠落が起こらず、同じ交換で元の順列へ戻れます。大きな問題で `std::find` の走査が重いときは、各番号の位置も状態に持たせ、交換と一緒に更新できます。

**似た問題**　各対戦の勝率を出すならS34。

### S26. まとめて行った検査から、当たりの箱K個を復元する

**使う機能**　`symmetric_move`、`bernoulli_loss`

**問題**　D個のうち当たりが必ずK個です。任意の箱の集合を検査すると、当たりを一つでも含めば陽性になります。検査結果はそれぞれ一定の確率で反転します。記録をよく説明するK個を答えます。

**入力**　`D K N error`、続いてN行の `集合の大きさ 箱番号の列 検査結果`。 $0<K<D$、 $0<\mathrm{error}<0.5$ とし、陽性は1、陰性は0です。

**出力**　当たりと推定したK個の番号を昇順に並べます。

**コード**　`sample_26_v17.cpp`

```cpp
// D個の箱のうち当たりがちょうどK個。複数箱をまとめて調べた結果から当たりを復元する。
#include "mcmc_estimator_v17.hpp"

struct Boxes {
    std::vector<int> id;  // 先頭K個を当たり、残りを外れと解釈する順列。
    std::vector<int> hit; // 箱番号から当たりかどうかを直ちに引く。
};

int main() {
    using S = McmcEstimator<Boxes>;
    using Row = S::Observation<std::vector<int>>;
    int d, k, n;
    double error;
    if (!(std::cin >> d >> k >> n >> error)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) {
        int size;
        std::cin >> size;
        r.input.resize(size);
        for (auto& i : r.input) std::cin >> i;
        std::cin >> r.value;
    }

    // [状態] 最初は先頭K箱を当たりとする。id と hit の対応は常に同時に更新する。
    Boxes start;
    start.id.resize(d);
    std::iota(start.id.begin(), start.id.end(), 0);
    start.hit.assign(d, 0);
    std::fill_n(start.hit.begin(), k, 1);

    // [予測] 集合に一つでも当たりがあれば陽性。誤報率と見逃し率は同じと仮定。
    auto predict = [error](const std::vector<int>& group, const Boxes& b) {
        for (int i : group) if (b.hit[i]) return 1 - error;
        return error;
    };
    auto loss = [](const Boxes&, const Row& r, double prob) {
        return S::bernoulli_loss(r.value, prob);
    };

    // [制約] K は 1 以上 D 未満。必ず当たりから一つ、外れから一つを選び交換する。
    auto move = S::symmetric_move(
        [k, d](const Boxes&, Boxes& b, S::Rng& rng, const S::MoveContext&) {
            const int i = rng.integer(k);
            const int j = k + rng.integer(d - k);
            std::swap(b.hit[b.id[i]], b.hit[b.id[j]]);
            std::swap(b.id[i], b.id[j]);
            return true;
        });
    auto model = S::make_observation_model(std::move(rows), predict, loss);
    auto fit = S::make_session({std::move(start)}, std::move(model), std::move(move));
    const auto r = fit.solve(S::Budget::for_steps(40'000));
    if (!r.state) return 1;
    // [出力] 番号順で当たりの箱を K 個出す。
    for (int i = 0; i < d; ++i) if (r.state->hit[i]) std::cout << i << ' ';
    std::cout << '\n';
}
```

**入力例**

```text
5 2 5 0.1
2 0 2 0
2 2 4 0
2 0 1 1
2 3 4 1
2 1 3 1
```

**出力例**

```text
1 3
```

**読み方**　最初の二つの陰性記録が正しければ0、2、4は外れです。残る1と3を選べば全ての記録が一致します。提案では当たりと外れを一つずつ交換するので個数は常にK個です。検査が陽性かどうかを読む配列と、交換対象を選ぶ配列を一緒に更新します。

**似た問題**　集合に含まれる値の合計ならS27。

### S27. 品物の合計重量から整数の内訳を復元する

**使う機能**　`integer`、`gaussian_loss`

**問題**　品物ごとの重さを直接測れず、いくつかを一緒に載せた結果だけが分かります。各重量は0以上の整数です。未知の内訳を一組推定し、別の組の合計も予測します。

**入力**　`D N upper`、N行の `個数 番号の列 測定合計 標準偏差`、最後に予測先の `個数 番号の列`。各重量の上限は `upper`、標準偏差は正です。合計は64ビット符号付き整数に収め、採点時の実数変換の精度も確保します。

**出力**　番号順の重量、次の行に指定された組の合計です。

**コード**　`sample_27_v17.cpp`

```cpp
// グループの合計重量だけが測れる。各品物の整数重量を推定して別の組の合計を答える。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Group = std::vector<int>;
    using Row = S::Observation<Group>;
    int d, n, upper;
    if (!(std::cin >> d >> n >> upper)) return 1;

    // [入力] 先頭の長さの後に品物番号を並べる。重複した番号はその個数分だけ数える。
    auto read_group = [] {
        int k;
        std::cin >> k;
        Group ids(k);
        for (int& id : ids) std::cin >> id;
        return ids;
    };
    std::vector<Row> rows(n);
    for (auto& r : rows) {
        r.input = read_group();
        std::cin >> r.value >> r.scale;  // 合計値と、合計値の測定誤差の標準偏差。
    }
    const Group query = read_group();

    // [状態] 初期値は上限の半分。品物番号と discrete の添字をそろえる。
    S::Parameters p;
    for (int j = 0; j < d; ++j) p.integer(upper / 2, 0, upper);
    auto predict = [](const Group& g, const McmcState& s) {
        std::int64_t total = 0;
        for (int j : g) total += s.discrete[j];
        return total;
    };

    // [採点] 連続的な秤の誤差を正規損失にする。観測の丸めが強い場合は損失を替える。
    auto loss = [](const McmcState&, const Row& r, std::int64_t sum) {
        return S::gaussian_loss(r.value, static_cast<double>(sum), r.scale);
    };
    auto model = S::make_observation_model(std::move(rows), predict, loss);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(80'000));
    if (!r.state) return 1;

    // [出力] 個々の整数と、未測定の組の合計。合計だけを求められたら最後の一行を残す。
    for (auto w : r.state->discrete) std::cout << w << ' ';
    std::cout << '\n' << predict(query, *r.state) << '\n';
}
```

**入力例**

```text
3 3 10
2 0 1 5 0.2
2 1 2 8 0.2
2 0 2 7 0.2
3 0 0 2
```

**出力例**

```text
2 3 5
9
```

**読み方**　2品ずつの和が5、8、7です。合計を2で割ると全重量10なので、それぞれ2、3、5です。最後の組は品物0を二つ含むため、 $2+2+5=9$ です。常に同じ組でしか現れない二品は、個別の重さを区別できない場合があります。

**似た問題**　グループ内の有無だけならS26。

### S31. 外れ値のある距離情報から格子上の目的地を当てる

**使う機能**　`integer`、`weight`、独自のloss

**問題**　いくつかの測定点から目的地までのマンハッタン距離を観測しました。信頼度の低い記録や故障したセンサーがあります。距離の重み付き絶対誤差の合計が小さい一マスを答えます。

**入力**　`H W N`、N行の `行 列 測定距離 重み`。縦横は正、座標は0始まり、重みは非負です。

**出力**　選んだ目的地の行と列です。

**コード**　`sample_31_v17.cpp`

```cpp
// 格子の複数地点から得た距離を手掛かりに、隠された目的地を一マス選ぶ。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Pos = std::array<int, 2>;  // 行、列の順。
    using Row = S::Observation<Pos>;
    int height, width, n;
    if (!(std::cin >> height >> width >> n)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) {
        // [入力] 重み0の故障センサーを残してよい。負の重みは使えない。
        std::cin >> r.input[0] >> r.input[1] >> r.value >> r.weight;
    }

    // [状態] 0始まりの行と列。探索可能な領域に穴があるときは prior で禁止する。
    S::Parameters p;
    const auto y = p.integer(height / 2, 0, height - 1);
    const auto x = p.integer(width / 2, 0, width - 1);
    auto predict = [=](const Pos& pos, const McmcState& s) {
        const auto dy = std::abs(s.discrete[y] - pos[0]);
        const auto dx = std::abs(s.discrete[x] - pos[1]);
        return static_cast<double>(dy + dx);
    };

    // [採点] 距離の絶対誤差。大きな外れの影響を抑え、行の重みはモデルに任せる。
    auto loss = [](const McmcState&, const Row& r, double dist) {
        return std::abs(r.value - dist);
    };
    auto model = S::make_observation_model(std::move(rows), predict, loss);
    auto fit = S::make_numeric_session(p, std::move(model));
    const auto r = fit.solve(S::Budget::for_steps(60'000));
    if (!r.state) return 1;

    // [出力] 整数座標を一組読む。1始まりの出題では入出力で変換する。
    std::cout << r.state->discrete[y] << ' ' << r.state->discrete[x] << '\n';
}
```

**入力例**

```text
6 7 5
0 0 6 1
0 6 4 1
5 0 7 1
5 6 99 0
4 3 8 0.1
```

**出力例**

```text
2 4
```

**読み方**　行2、列4なら最初の三測定の距離は6、4、7です。四つ目の99は重み0、最後の測定は重み0.1です。故障した行は予測も採点もスキップされます。重みは `loss` の外で一度だけ掛かります。

**似た問題**　複数の探知器の反応確率があるならS23。

### S23. 複数の探知器が反応した位置を絞る

**使う機能**　`hastings_move`、`sample_each`、`Rng`

**問題**　物体があるのはKマスのうち一つです。物体の位置が決まれば各探知器は独立に反応し、それぞれの反応率が分かっています。正解すると1点を得るとき、どのマスを答えるとよいかを求めます。候補の生成には別途用意された重み付きのくじを利用します。

**入力**　`K N`、K個の事前重み、K個の提案重み、続いてN行の `反応の有無 各マスに置いた場合の反応率K個`。Kは2以上、反応は0か1、両重みは正、各反応率は0より大きく1未満です。

**出力**　選んだマスの番号と、そのマスに物体がある確率の推定値です。

**コード**　`sample_23_v17.cpp`

```cpp
// 探知器の反応をもとに、隠された物体のあるマスを一つ選ぶ。
#include "mcmc_estimator_v17.hpp"

struct Cell { int id = 0; };

int main() {
    using S = McmcEstimator<Cell>;
    int k, n;
    if (!(std::cin >> k >> n)) return 1;

    // [入力] prior は物体のある確率に比例する重み。q は候補を試す頻度の重み。
    std::vector<double> prior(k), q(k);
    for (auto& x : prior) std::cin >> x;
    for (auto& x : q) std::cin >> x;
    const double total = std::accumulate(q.begin(), q.end(), 0.0);
    for (auto& x : q) x /= total;
    std::vector<double> cdf(k);
    std::partial_sum(q.begin(), q.end(), cdf.begin());
    cdf.back() = 1.0;

    // [採点] sensor[j][i] は i に物体があるとき j が反応する確率。
    std::vector<int> signal(n);
    std::vector<std::vector<double>> sensor(n, std::vector<double>(k));
    for (int j = 0; j < n; ++j) {
        std::cin >> signal[j];
        for (auto& x : sensor[j]) std::cin >> x;
    }
    auto energy = [&](const Cell& s) {
        double e = -std::log(prior[s.id]);
        for (int j = 0; j < n; ++j) {
            e += S::bernoulli_loss(signal[j], sensor[j][s.id]);
        }
        return e;
    };

    // [提案] 一様でないくじから移動先を選ぶ。逆向きと順向きの比を対数で返す。
    auto move = S::hastings_move(
        [&](const Cell& cur, Cell& next, S::Rng& rng, const S::MoveContext&) {
            const auto it = std::upper_bound(cdf.begin(), cdf.end(), rng.uniform());
            next.id = static_cast<int>(it - cdf.begin());
            return std::log(q[cur.id]) - std::log(q[next.id]);
        });

    // [集計] 反応と重みの配列は参照先なので、fit を使い終えるまで保持する。
    auto fit = S::make_session(std::vector<Cell>{{0}}, energy, std::move(move));
    std::vector<int> hits(k, 0);
    const auto r = fit.sample_each(S::Budget::for_steps(100'512),
        [&](const Cell& s, double, int) { ++hits[s.id]; });
    if (r.emitted == 0) return 1;
    // [出力] 正解すると1点の設定。場所別の配点が違うなら頻度に配点を掛けて比べる。
    const auto best = std::max_element(hits.begin(), hits.end());
    std::cout << best - hits.begin() << ' ' << static_cast<double>(*best) / static_cast<double>(r.emitted) << '\n';
}
```

**入力例**

```text
3 2
1 1 1
4 3 3
1 0.2 0.8 0.5
0 0.8 0.1 0.6
```

**出力例**

```text
1 0.74896
```

**読み方**　入力例では、最初の探知器は反応し、次は反応しません。各位置の相対重みは0.04、0.72、0.20であり、マス1の確率は $0.72/0.96=0.75$ です。提案の重みは探し方にだけ使います。`prior` や反応確率に混ぜると答えが変わります。位置を全列挙できる小問なら、これらの積を直接比較できます。複合状態に拡張して提案方法を変えた場合はA10の確率比も見直します。

**似た問題**　次の質問を選ぶならS29。

## 6　不確かさを含む予測と行動選択

### S16. 二つの設定で次の測定値の平均と分散を求める

**使う機能**　`sample`、`mean`、`variance`

**問題**　校正中の装置について、測定値を $ax+b$ と独立な正規誤差の和で表します。二つの設定で、次に一度だけ測る値の平均と分散を出します。係数に関する不確かさと、測定ごとの誤差の両方を含めます。

**入力**　`N`、N行の `x y`、予測先 `q1 q2`。測定の標準偏差は過去も今後も0.5とします。

**出力**　予測先ごとの平均二つ、同じ順に予測分散二つです。

**コード**　`sample_16_v17.cpp`

```cpp
// 複数の入力で予測平均と分散を出す
// 予測点を増やすときは入力、sample の戻り値、出力の順を同時に替える。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<double>;

    int n;
    if (!(std::cin >> n)) {
        return 1;
    }

    std::vector<Row> rows(n);
    for (auto& r : rows) {
        std::cin >> r.input >> r.value;
    }

    // [状態] 初期値と上下限を問題に合わせる。登録時の添字で結果を読む。
    S::Parameters p;
    const auto a = p.real(0, -10, 10); // 傾きaは実数、初期値0、範囲[-10,10]。
    const auto b = p.real(0, -10, 10); // 切片bも実数、初期値0、範囲[-10,10]。

    // [予測] ここは一次式。入力を変えるときは Row、読み取り、式の3か所をそろえる。
    auto predict = [=](double x, const McmcState& s) {
        return s.real[a] * x + s.real[b];
    };

    double q1, q2;
    std::cin >> q1 >> q2;
    // 既知の観測ノイズの標準偏差。
    for (auto& row : rows) {
        row.scale = 0.5;
    }

    S::Param param; // 標本採取の設定。
    param.warmup_steps = 2000; // 準備の総遷移数。十分な混合の保証ではない。
    param.sample_stride = 2; // 各鎖で2遷移ごとに一標本を記録。

    // 損失の尺度を保つ。
    auto session =
        S::make_numeric_session(p, S::make_observation_model(rows, predict), param);
    // まず良い係数付近へ移動する。
    session.solve(S::Budget::for_steps(30'000));

    // [集計] 係数の組ごとに予測する。将来の測定の分散には、ここで得た分散に観測分散も加える。
    const auto r = session.sample(S::Budget::for_steps(42'000), [&](const McmcState& s) {
        // 平均する値を標本ごとに計算する。
        return std::array<double, 2>{predict(q1, s), predict(q2, s)};
    });
    // optional<array>への参照。0標本なら空。
    const auto& mean = r.summary.mean();
    // optional<array>のコピー。2標本未満なら空。
    const auto variance = r.summary.variance();
    // 空を確認してから読む。
    if (!mean || !variance) {
        std::cout << "NOT_ENOUGH_SAMPLES\n";
        return 0;
    }

    // [出力] 将来の測定値に含まれる分散。条件付き平均だけなら noise_var を足さない。
    const double noise_var = 0.5 * 0.5;  // 次の測定精度も同じと仮定。
    std::cout << std::setprecision(10) << (*mean)[0] << ' ' << (*mean)[1] << ' '
              << (*variance)[0] + noise_var << ' ' << (*variance)[1] + noise_var << '\n';
}
```

**入力例**

```text
4
0 1
1 3
2 5
3 7
4 5
```

**出力例**

```text
9.011236162 11.01692257 0.621470467 0.9156708927
```

**読み方**　測定値は $2x+1$ に沿い、予測平均は9と11付近です。標本ごとの平均表示の分散は約0.37と0.67、測定分散はどちらも0.25です。合計すると約0.62と0.92になります。今後の測定精度が違うなら最後に足す値を変えます。条件付きの分散も未知なら標本ごとの測定分散を平均して足します。

**似た問題**　過少と過大の損失が違うならS17。

### S17. 不足と余りの単価が異なる発注量を選ぶ

**使う機能**　`sample_each`、分位点

**問題**　一つの未知の必要量 $d$ を何度か調査しました。実数で発注量 $q$ を決めます。不足1単位の費用が $c_ {u}$、余りが $c_ {o}$ のとき、次の費用の期待値を小さくします。

$$L(q,d)=c_ {u}\max(d-q,0)+c_ {o}\max(q-d,0)$$

**入力**　`N sigma shortage surplus`、N個の調査値です。測定の標準偏差と両単価は正で、必要量は0から100の一様事前分布を仮定します。

**出力**　推奨する発注量です。

**コード**　`sample_17_v17.cpp`

```cpp
// 発注が足りないときと余るときで費用が違う。期待費用を小さくする発注量を求める。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;
    int n;
    double sigma, shortage, surplus;
    if (!(std::cin >> n >> sigma >> shortage >> surplus)) return 1;
    std::vector<Row> rows(n);
    for (int i = 0; i < n; ++i) {
        rows[i].input = i;
        std::cin >> rows[i].value;
        rows[i].scale = sigma;
    }

    // [状態] 各調査は同じ未知の必要量を測る。日ごとに別の需要が発生する設定とは区別する。
    S::Parameters p;
    const auto d = p.real(50, 0, 100);
    auto predict = [d](int, const McmcState& s) { return s.real[d]; };
    auto model = S::make_observation_model(std::move(rows), predict);
    S::Param opt;
    opt.warmup_steps = 2'000;
    auto fit = S::make_numeric_session(p, std::move(model), opt);

    // [集計] 分位点を後で求めるため、必要な成分だけを保存する。
    std::vector<double> needs;
    needs.reserve(80'000);
    for (int part = 0; part < 2; ++part) {
        // 同一条件で予算を分割。観測を追加するなら分布が変わるため needs を作り直す。
        fit.sample_each(S::Budget::for_steps(41'000), [&](const McmcState& s, double, int) {
            needs.push_back(s.real[d]);  // 棄却後に同じ量が再度出た回も残す。
        });
    }
    if (needs.empty()) return 1;

    // [意思決定] 不足と余剰の単価から分位点を決める。同額なら中央値。
    const double q = shortage / (shortage + surplus);
    const auto count = static_cast<double>(needs.size());
    const auto rank = std::clamp<std::size_t>(
        static_cast<std::size_t>(std::ceil(q * count)), 1, needs.size());
    std::nth_element(needs.begin(), needs.begin() + static_cast<std::ptrdiff_t>(rank - 1),
                     needs.end());
    std::cout << needs[rank - 1] << '\n';
}
```

**入力例**

```text
4 2 3 1
8 12 11 9
```

**出力例**

```text
10.685
```

**読み方**　少し多く発注すると、不足しているときには費用が下がり、余るときには上がります。この釣り合いを取る位置は、必要量の分布の下から $c_ {u}/(c_ {u}+c_ {o})$ の分位点です。不足3、余り1では75%点で、入力例の平均10より少し大きい約10.67です。整数しか選べないなら前後の整数を標本で採点します。日ごとに需要が変わる設定では、その日の需要の揺れも予測分布に入れます。

**似た問題**　候補として操作と費用表が与えられるならS35。

### S29. 誤答が混ざる大小ヒントから次に尋ねる境界を選ぶ

**使う機能**　`integer`、`bernoulli_loss`、`sample_each`

**問題**　秘密の整数に対し、「この値以下か」を尋ねると、一定の確率で反転した回答が返ります。残された境界の候補のうち、次の一問から得られる情報が多いものを選びます。

**入力**　`limit N M error`、N行の `しきい値 回答`、続いて選べる境界M個です。整数は0から `limit` まで の一様分布、回答は「以下」で1、超えると0です。Mは正、反転率は全問で同じで $0<\mathrm{error}<0.5$ とします。

**出力**　次に質問するしきい値です。

**コード**　`sample_29_v17.cpp`

```cpp
// 嘘を含む大小ヒントが届く。次の一問でなるべく候補を二分するしきい値を選ぶ。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<int>;
    int limit, n, m;
    double error;
    if (!(std::cin >> limit >> n >> m >> error)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) std::cin >> r.input >> r.value;  // 「秘密の値は t 以下か」の0/1回答。
    std::vector<int> options(m);
    for (int& t : options) std::cin >> t;

    // [状態] 秘密の整数。事前分布は0から limit まで一様。各回答は独立に反転する。
    S::Parameters p;
    const auto key = p.integer(limit / 2, 0, limit);
    auto predict = [key, error](int t, const McmcState& s) {
        return s.discrete[key] <= t ? 1 - error : error;
    };
    auto loss = [](const McmcState&, const Row& r, double yes) {
        return S::bernoulli_loss(r.value, yes);
    };
    auto model = S::make_observation_model(std::move(rows), predict, loss);
    auto fit = S::make_numeric_session(p, std::move(model));

    // [集計] 一つの標本で全ての次の質問を評価。同じ順番で回答確率を足す。
    std::vector<double> sum(m);
    const auto report = fit.sample_each(S::Budget::for_steps(80'512),
        [&](const McmcState& s, double, int) {
            for (int j = 0; j < m; ++j) sum[j] += predict(options[j], s);
        });
    if (report.emitted == 0) return 1;
    // [選択] 全問で誤答率が同じなら、回答が半々に近いほど一問の情報量が大きい。
    const double half = static_cast<double>(report.emitted) / 2;
    int best = 0;
    for (int j = 1; j < m; ++j) {
        if (std::abs(sum[j] - half) < std::abs(sum[best] - half)) best = j;
    }
    std::cout << options[best] << '\n';
}
```

**入力例**

```text
7 2 3 0.1
1 0
5 1
0 3 6
```

**出力例**

```text
3
```

**読み方**　1以下ではないという回答と、5以下という回答から、2〜5が有力です。候補0、3、6では3が二つずつに分けます。誤答率が共通なら、真値を知った後も残る回答の不確かさがどの質問でも同じなので、回答確率が0.5に最も近い質問が適します。質問ごとに精度や得点が異なる場合は、目的に合わせて評価式を替えます。小さい整数範囲なら全候補の重みを直接計算して検算できます。

**似た問題**　場所を一つ確定するならS23。

### S35. 装置の種類が不明なまま、平均費用の小さい操作を選ぶ

**使う機能**　`prior`、`category`、`sample_each`

**問題**　装置はAかBです。各試験の種類別成功確率と、観測された成否が分かっています。装置の種類を外したときの損失が操作によって違います。操作ごとの期待費用を比べ、一つを提出します。

**入力**　`N M probA`、N行の `pA pB result`、M行の `costA costB`。Mは1以上で操作番号は0始まりです。成否は成功1、失敗0です。全ての確率は0より大きく1未満とします。

**出力**　推奨操作の番号と、その操作の平均費用です。

**コード**　`sample_35_v17.cpp`

```cpp
// 複数の行動から平均損失の小さいものを選ぶ
// 別の候補に替えるときは cost の列と状態の対応を確認し、問題の採点を標本ごとに計算する。
#include "mcmc_estimator_v17.hpp"

int main() {
    using S = McmcEstimator<>;
    using Row = S::Observation<std::array<double, 2>>;

    // [入力] 試験ごとに A と B それぞれの成功率、実際の成否を受け取る。
    int n, m;
    double prob_a;
    if (!(std::cin >> n >> m >> prob_a)) return 1;
    std::vector<Row> rows(n);
    for (auto& r : rows) std::cin >> r.input[0] >> r.input[1] >> r.value;

    // cost[j][k] は、種類 k の装置で行動 j を選んだときの損失。小さい方が良い。
    std::vector<std::array<double, 2>> cost(m);
    for (auto& c : cost) std::cin >> c[0] >> c[1];

    // [状態] 観測に共通する種類。0が A、1が B。
    S::Parameters p;
    const auto type = p.category(0, 2);
    auto predict = [type](const auto& rates, const McmcState& s) {
        return rates[static_cast<std::size_t>(s.discrete[type])];
    };
    // [採点] 既知の確率を直接使う。prior は装置一台につき一度だけ加える。
    auto loss = [](const McmcState&, const Row& r, double prob) {
        return S::bernoulli_loss(r.value, prob);
    };
    auto prior = [type, prob_a](const McmcState& s) {
        return S::bernoulli_loss(s.discrete[type] == 0, prob_a);
    };
    auto model = S::make_observation_model(std::move(rows), predict, loss, prior);
    auto fit = S::make_numeric_session(p, std::move(model));

    // [集計] 1標本で全行動を比較する。行動の良し悪しは推定の energy に加えない。
    std::vector<double> sum(m, 0.0);

    // [予算] 既定の準備512回を含む。採取間隔1なので残り8万回で集計する。
    const auto report = fit.sample_each(S::Budget::for_steps(80'512),
        [&](const McmcState& s, double, int) {
            const auto k = static_cast<std::size_t>(s.discrete[type]);
            for (int j = 0; j < m; ++j) sum[j] += cost[j][k];
        });
    if (report.emitted == 0) {
        std::cout << "NO_SAMPLES\n";
        return 0;
    }
    // [出力] 全行動の標本数は同じなので総和で選べる。得点最大化なら max_element。
    const auto best = std::min_element(sum.begin(), sum.end());
    std::cout << (best - sum.begin()) << ' ' << std::setprecision(10)
              << *best / static_cast<double>(report.emitted) << '\n';
}
```

**入力例**

```text
1 3 0.8
0.25 0.75 1
0 10
6 0
3 3
```

**出力例**

```text
2 3
```

**読み方**　A、Bの事後確率は順に $4/7$ と $3/7$ です。三つの操作の期待費用は $30/7$、 $24/7$、3です。Aの可能性の方が高くても、Aなら費用0の操作0を選ぶと、Bだった場合の費用が10も掛かります。操作2ならどちらでも3です。種類が二つならこのように直接計算できます。状態を増やすときも、標本ごとに各行動を採点する部分を使えます。

**似た問題**　種類の確率だけを答えるならS06B。

## 実装中に引く公開APIと設計上の注意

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
