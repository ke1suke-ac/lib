# 能動的クエリ選択（ActiveQuerySelector）サンプルコード集

## 1. 何を解くライブラリか？

封筒の中の単語を、辞書にある5個のどれかと分かっているとする。答えてもらえるのは「何文字目が何か」という質問一つ。全単語に共通する文字を聞いても候補は減らない。答えによって候補をうまく分けられる文字を聞けば、少ない質問で正体に近づける。

このライブラリは、**あり得る世界（仮説）、それぞれの確からしさ、今できる質問、各世界で返ってきそうな答え**を受け取り、目的に最も役立つ質問を選ぶ。読み取り器が誤る場合も扱える。知りたいものは仮説の正体だけとは限らない。「産地を一つ当てたい」「人数の予測を外したくない」「配送ミスと検査にかかる費用を抑えたい」といった目的も指定できる。

### 1.1 「聞く価値」を表す目的関数

| 記号 | 意味 |
|---|---|
| $N, h$ | 仮説数とその番号。 $h$ は0から $N-1$。例えば5単語なら、1個の仮説が1単語に対応する |
| $w(h), w$ | 仮説 $h$ が正しいと現在考える確率と、その全体の分布。確率の総和は1 |
| $\mathcal Q, q$ | 今選べる質問の集まりと、そのうちの1問。例えば $q$ が「3文字目を聞く」 |
| $K, y$ | 回答の種類数と回答番号。 $y$ は0から $K-1$。A～Zを答えるなら $K=26$ |
| $p(y\mid h,q)$ | 仮説 $h$ が正しいときに質問 $q$ をして、回答 $y$ が返る確率。記号 $\mid$ の右は前提条件 |
| $s(q,y)$ | 質問前に見積もった回答 $y$ の確率。各仮説での回答確率を $w(h)$ で重み付けした平均 |
| $w^{q,y}$ | 質問 $q$ に $y$ が返った後の仮説分布。 $w^{q,y}(h)$ はその中の仮説 $h$ の確率 |
| $R(w)$ | 現在の不確かさ、または今の知識で最善の判断をしても残る平均損失。何を減らしたいかで定義が変わる |
| $G(q), c(q), S(q)$ | 質問の生の改善量、質問費用、費用を差し引いたスコア。費用を指定するのは意思決定の場合で、それ以外の目的では0 |
| $q^{\ast}$ | スコアを最大にする質問。最適な質問が複数あることもある |

質問前の予測と、回答が来たときの確率の更新は次の式でつながる。

$$s(q,y)=\sum_ {h=0}^{N-1}w(h)\cdot p(y\mid h,q)$$

$$w^{q,y}(h)=\frac{w(h)\cdot p(y\mid h,q)}{s(q,y)}\qquad(s(q,y)>0)$$

例えば、同じ重みの仮説A・Bのうち、「はい」がAでは0.8、Bでは0.2の確率で返るとする。「はい」を聞いた後は、AとBの重みの比が4対1になる。起こり得る全回答について、聞いた後の損失をこのように考える。1問の目的関数は次のとおり。

$$G(q)=R(w)-\sum_ {y:s(q,y)>0}s(q,y)\cdot R(w^{q,y})$$

$$S(q)=G(q)-c(q),\qquad S(q^{\ast})=\max_ {q\in\mathcal Q}S(q)$$

$R(w)$ が「聞く前」、和が「聞いた後の平均」で、その差が聞く価値である。APIの `gain` が $G(q)$、`score` が $S(q)$ に対応する。例えば質問前の平均損失が10、質問後の平均が6、質問費用が1なら、`gain=4`、`score=3`。質問しない選択が許される問題では、最大の `score` を、聞かない場合の改善量0と比べられる。

### 1.2 何を正解とするかで、良い質問は変わる

| 目的 | $R(w)$ をどう読むか | 改善量の単位 |
|---|---|---|
| 仮説自体を知る | 仮説の分布のエントロピー。どれくらい答えが絞れていないかを測る量 | ビット |
| グループを知る | 同じラベルの仮説の確率を合計して得た、ラベル分布のエントロピー | ビット |
| 一つのラベルを当てる | 最も有力なラベルを答えた際の誤答確率。最多ラベルが正しい確率が0.7なら損失は0.3 | 正答確率の増分 |
| 数値を当てる | 重み付き平均を予測値としたときの、予測誤差の二乗の平均 | 対象の単位の二乗 |
| 最終行動を選ぶ | 用意した行動をそれぞれ取った場合の期待損失のうち最小のもの | 設定した損失の単位 |

エントロピーは、各結果 $i$ が確率 $v(i)$ で起こる分布 $v$ について、次式で定める。 $\log_ {2}$ は底2の対数。確率0の項は足さない。結果が確定していれば0ビット、等確率の二択なら1ビットである。

$$H(v)=-\sum_ {i:v(i)>0}v(i)\log_ {2}v(i)$$

複数問後のラベル正答率を目的にするときは、「聞いた後」を**指定手数が終わった後**と読む。途中の回答に合わせて次の質問を選べる。この場合、選ばれるのはその計画の最初の1問である。質問の送信、実回答の取得、最後にどのラベルや行動を提出するかは呼び出し側が受け持つ。

## 2. APIリファレンス

対象は C++20 の [active_query_selector_v11.hpp](./active_query_selector_v11.hpp)。本体はグローバル名前空間の `ActiveQuerySelector<Model>`。区間変換関数だけは `active_query` 名前空間にある。以下では `s` を作成済みのセレクター、`S` をその型（`decltype(s)`）とする。表の呼び出しは引数順を示す。**省略可と明記した引数以外はすべて必須で、デフォルト値はない。公開の列挙型はない。** 回答番号・ラベル番号の意味は使い手が決める。

### 2.1 コンストラクタ、モデル、仮説の状態

| 呼び出し | パラメータと有効範囲 | 戻り値・効果 |
|---|---|---|
| `ActiveQuerySelector(n, k, model)` | `n` は正の仮説数、`k` は正の回答数（ともに `std::size_t`）。`model` は下表の予測関数 | セレクターを構築。仮説番号0～`n-1` に等確率を置く |
| `ActiveQuerySelector(weights, k, model)` | `weights` は個数を取得できる非空の列。各要素は `double` に変換できる有限の非負値、少なくとも一つは正。`k` と `model` は同上 | セレクターを構築。重みの合計を1に正規化して所有する。仮説数は列の長さ |
| `s.weights()` | 引数なし | `std::span<const double>`。仮説番号順の読み取り専用ビュー。更新・`reset` 前の状態を残すには値をコピーする |
| `s.reset(weights)` | コンストラクタと同じ条件の新しい重み列。長さの変更も可能 | `void`。得ていた証拠を捨てて分布を再初期化。モデルと回答数は同じ。表を使うモデルなら新しい全仮説番号が表の範囲内であること |

`model(h, q)` は「仮説番号 `h` が真のとき、質問の**値** `q` に何が返るか」を表す。モデルは値としてセレクターに格納される。参照キャプチャした表はセレクターの使用中も生存させる。選択では `const` で呼び出せるモデルを使い、同じ仮説・質問への予測が呼び出し順に依存しないようにする。乱数を引いて実測を模擬するのは、選んだ質問を利用側で実行する段階である。

| `model(h,q)` の戻り値 | 範囲と解釈 | 例 |
|---|---|---|
| 整数型（`bool` を含む） | 0以上 `k` 未満の**確定回答番号**。`false` は0、`true` は1 | 文字番号25が必ず返るなら整数 `25` |
| 浮動小数点型 | `k==2` 専用。値 `p` は0以上1以下で、**回答1が出る確率**。回答0の確率は `1-p` | `0.8` は80%の確率で回答1。`k>2` で `1.0` を回答番号1の意味には使えない |
| `pred[y]` で読める確率列 | 回答番号順に `k` 要素、各値は0以上1以下で合計1。大きさを持つ型は長さ `k`。参照やポインタで返す場合も読み取り中に全要素が有効なこと | `std::array<double,3>{0.1,0.3,0.6}`。整数の入った列でも要素は回答確率として解釈される |

### 2.2 質問を選ぶメソッド

どのメソッドも現在の分布を読み、実測は反映しない。共通引数 `queries` は候補質問の列。`std::ranges::size(queries)` と `queries[i]` で個数と要素を得られる型を渡す。空の列も指定できる。最後の **`opt` は全行で省略可**。既定値は相対・絶対とも無制限の `S::Options`（2.4節）。返す候補の `index` は、この呼び出しに渡した列における**位置**。同一スコアの評価済み候補では、元の列で先にあるものを優先する。

| 呼び出し | 固有引数の意味・範囲 | 戻り値と選択基準 |
|---|---|---|
| `s.select(queries, opt)` | 固有引数なし | `S::Result`。仮説全体についての期待情報利得が最大の質問 |
| `s.select_for_target(queries, label, opt)` | `label(h)` は仮説に対応する**整数型**のラベル。負値・飛び番号・重複可 | `S::Result`。同じラベルをまとめた分布の期待情報利得が最大の質問 |
| `s.select_for_accuracy(queries, label, opt)` | `label(h)` の条件は同じ。一つの仮説ごとに別ラベルにしたいなら `h` 自身を返す | `S::Result`。回答後に最多ラベルを一つ答えたときの期待正答率の増分が最大の質問 |
| `s.select_for_squared_error(queries, value, opt)` | `value(h)` は仮説に対応する有限な実数（`double` に変換可能）。正負とも可 | `S::Result`。最適な数値予測の期待二乗誤差が最も減る質問。予測値は観測後の重みを使って別途求める |
| `s.select_for_decision(queries, actions, loss, opt)` | `actions` は個数・位置アクセスが可能な最終行動列。質問が非空なら1行動以上。`loss(a,h)` は行動の**値** `a` を真の仮説 `h` で行った有限な損失。小さい方がよく、負値も可 | `S::Result`。最小期待損失の改善が最大の質問。質問費用の既定値は全て0 |
| `s.select_for_decision(queries, actions, loss, cost, opt)` | 上記の引数に `cost(q)` を追加。質問の値 `q` ごとの有限な費用を、`loss` と同じ単位で返す。負の値は補助に相当 | `S::Result`。`gain-cost(q)` を最大化。質問しない選択は利用側で判定 |
| `s.select_for_accuracy_plan(queries, label, turns, opt)` | 同じ条件の整数ラベル。`turns` は最初の質問を含む正の手数（`std::size_t`）。候補数より大きければ候補数まで | `S::PlanResult`。途中回答に応じて残りの質問を選べるとき、最終正答率を改善する最初の質問 |
| `s.select_screened(queries, samples, finalists, rng, opt)` | `samples` は正の標本予算、`finalists` は正の精査候補数（`std::size_t`）。`rng` は `std::uniform_random_bit_generator` を満たす変更可能な乱数器への参照。`std::mt19937` など | `S::ScreenedResult`。仮説全体の情報利得を共通標本で概算し、残った候補を全有効仮説で精査 |

**先読みの適用条件。** ある仮説のもとで、各回の観測ノイズは条件付き独立とする。どの枝でも残った候補位置が合法であること。同じ枝で同じ候補**位置**は再使用しない。独立に同じセンサーを2回読めるなら、同じ値を別々の2位置に置ける（例08）。今回の `best` は先頭の質問だけを示す。実回答で更新した後、使用済み位置を除いて次の質問を選び直す。手数1は `select_for_accuracy` と同じ目的になる。

**粗評価の読み方。** `samples` は候補ごとに常に同数を使う約束ではなく、段階間で配分される標本予算。`samples` が正の表示重みを持つ仮説数以上、`finalists` が候補数以上、または `k==1` なら、通常の `select` に切り替わり `screened=0`。標本を使うと乱数器は進む。期限なしで再現したいときは、同じ環境で入力・候補順・乱数器の初期状態をそろえる。

### 2.3 実観測を反映するメソッドと補助関数

| 呼び出し | 各引数の意味・範囲 | 戻り値と効果 |
|---|---|---|
| `s.observe(q, y)` | `q` は実際に聞いた質問の**値**。`y` は0以上 `k` 未満の回答番号（`std::size_t`）。`q` を直前に `select` した必要はない | `bool`。予測に従って分布を更新できれば `true`。現在あり得る全仮説で不可能な観測なら `false` で分布を保つ |
| `s.observe_log_likelihood(log_like)` | `log_like(h)` は「今回の実測」の仮説別**自然対数尤度**。有限値または負の無限大。尤度0は負の無限大、全仮説に共通な加算定数は任意。連続値では確率密度の対数も可 | `bool`。成功時は `true`（重みが同じ比率のままでも成功）。全仮説で不可能なら `false` で分布を保つ |
| `active_query::integer_bands(edges, log_mass)` | `edges` は厳密昇順の `std::array<int,E>` で `E≥2`。`log_mass(lo,hi)` は両端を含む整数区間 `[lo,hi]` の確率の自然対数。正の確率なら0以下の有限値、確率0なら負の無限大 | `std::array<double,E-1>`。要素 `i` は `[edges[i],edges[i+1])` の通常確率。正規化や両端の外側の付け足しは行わない |

`observe` は、モデルに `const` と非`const` の両方の呼び出しがあれば選択と同じ `const` 版を使う。観測更新だけなら非`const` のみのモデルも使える。同一測定を `observe` と `observe_log_likelihood` の両方で処理すると、同じ証拠を2回数えることになる。確率列の総和や添字などは呼び出し側が満たす入力条件であり、`false` は不正な引数全般を検出する戻り値ではない。

### 2.4 時間制限、戻り値、デバッグ出力

`S::Options` は次の2フィールドを持つ。各選択呼び出しに渡す。両方を指定すると早い方の期限が効く。時間の確認は協調的で、実行中のユーザーのコールバックは強制的に中断されない。

| フィールド・型 | 値の意味 | デフォルト |
|---|---|---|
| `time_limit_us`（`std::optional<std::int64_t>`） | 呼び出し当たりのマイクロ秒。指定値は0以上。0は即時期限。`INT64_MAX` は相対制限を設けない扱い | `std::nullopt` |
| `deadline`（`std::chrono::steady_clock::time_point`） | 共有できる絶対期限。過去なら既に期限到達。相対予算との併用可 | 同じ型の `time_point::max()` |

`S::Choice` は候補一つ、`S::Result` は選択1回分。`S::PlanResult` と `S::ScreenedResult` は `Result` を継承する。

| フィールド | 値の意味・範囲 | 初期状態 |
|---|---|---|
| `Choice::index`（`std::size_t`） | 選ばれた質問位置。返却時は0以上、候補数未満 | メンバー初期値の指定なし |
| `Choice::gain`（`double`） | 費用控除前の非負の改善量。情報はビット、正答率は確率差、二乗誤差と損失は各目的の単位 | メンバー初期値の指定なし |
| `Choice::score`（`double`） | 順位付けに使う値。意思決定では `gain-cost` なので負もあり得る。その他は `gain` と同じ | メンバー初期値の指定なし |
| `Result::best`（`std::optional<Choice>`） | 返せる候補があればその情報、なければ空。時間切れでも候補を含む場合がある | 空 |
| `Result::evaluated`（`std::size_t`） | 評価完了扱いの候補数。0～候補数。先読みでは返却時の深さ、粗評価付きでは精査の件数。自明な同点を一括評価することもあり、モデル呼び出し回数とは異なる | 0 |
| `Result::timed_out`（`bool`） | 期限到達で評価を打ち切ったとき `true`。空候補列は `false` のまま `best` が空 | `false` |
| `PlanResult::turns`（`std::size_t`） | 返した値を評価した手数。`best` が空なら0。期限ありでは、候補を1件以上完了した最深段階。全候補がその深さで完了したとは限らない | 0 |
| `ScreenedResult::screened`（`std::size_t`） | 初回の粗評価が完了した質問数。0～候補数。精査件数は `evaluated` を見る | 0 |

| メソッド・演算子 | 引数 | 戻り値・使い方 |
|---|---|---|
| `r.index_or(fallback)` | `fallback` は任意の `std::size_t`。既定値なし | `std::size_t`。`best` があればその `index`、なければ指定値。候補が空ならどの位置も参照できない |
| `r.approximate()`（`ScreenedResult`） | なし | `bool`。`best` があり、かつ `evaluated==0` のときだけ真。偽でも粗評価で捨てた候補を含めた最適性までは保証しない |
| `operator<<(os, choice)` / `operator<<(os, result)` / `operator<<(os, plan_result)` / `operator<<(os, screened_result)` | `os` は `std::ostream&`、右辺はそれぞれの型の定数参照。どちらも必須 | 同じ `std::ostream&` を返す。`std::cout << r` や `std::cerr << *r.best` と書ける。後者は `best` の有無を確かめて使う |

ストリーム出力は候補の中身、評価件数、時間切れを1行にまとめ、派生型は手数または粗評価情報も添える。空候補は `best=none` と表示する。改行や浮動小数点数の表示精度は利用側で指定できる。

## 3. ユースケース

各例は独立したプログラムである。使いたい例のコード全体を `example.cpp` に、同じ例の入力例を `input.txt` に保存する。同じフォルダにヘッダ `active_query_selector_v11.hpp` を置き、次のように実行できる。

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion example.cpp -o example
./example < input.txt
```

標準入力の数値は各例に記した範囲で、期待値などが浮動小数点数で表現できる値を使う。例中で「実回答」として標準入力から読む値は、実機なら質問を選んで送った後に届く値に置き換える。出力例はGCC 12.2での値である。

| 用途 | 該当するサンプル |
|---|---|
| モデルから質問を選ぶ | [01 単語の文字位置](#01-辞書の単語を知るには何文字目を聞くか) ／ [02 誤検知するセンサー](#02-誤検知のあるセンサーを選び実測値で確率を更新する) ／ [09 時刻の帯](#09-到着時刻の予測から早い定刻遅いの回答を作る) ／ [12 「不明」も観測](#12-読み取り失敗も一つの観測として印字方式を見分ける) ／ [19 地図の長方形](#19-地図上で調べる長方形を一つ選ぶ) |
| 最終目的を変える | [03 産地の情報量と正答率](#03-陶器の産地を知りたいときと一つだけ言い当てたいとき) ／ [04 来客数の誤差](#04-来客数を予測するためどの指標を確認するか) ／ [05 配車の損失](#05-積み残しと空きスペースの損失から配車前の確認を選ぶ) ／ [06 有料検査と見送り](#06-有料検査を依頼するかそのまま仕分けるか) ／ [20 二つの数値目標](#20-個数と作業時間の二つの予測を同時に改善する) |
| 複数回・複数件の検査を設計する | [07 版の特定](#07-表示が初めて変わった版を残り手数から逆算して探す) ／ [08 独立な再撮影](#08-同じ場所を何回撮れば色を当てやすくなるか) ／ [11 相関するランプ](#11-単独では情報のない二つのランプを一緒に読む) ／ [17 配線の校正](#17-測定器の恒常的な反転を対象の状態と同時に推定する) ／ [21 回答で解禁される検査](#21-前の回答で次に実施できる検査が変わる) ／ [22 事前に発注する検査の組](#22-二つの検査を結果を見る前にまとめて発注する) |
| 実データを分布に取り込む | [10 連続値の温度](#10-温度計の連続値からどの箱に近いかを推定する) ／ [15 ロットの切り替え](#15-ロットが替わるたびに過去の観測を引き継がず検査をやり直す) ／ [16 矛盾記録の検出](#16-矛盾したスキャンが混じる記録から失敗した更新だけを検出する) ／ [18 要約で選び生値で更新](#18-測定前は粗い区分で採点し実測後は元の整数値を生かす) |
| 計算予算に収める | [13 多数候補の絞り込み](#13-大量のアンケート項目を標本で絞ってから精査する) ／ [14 画面の応答期限](#14-画面の応答期限を守り評価が間に合わなければ既定質問を使う) |

### 01 辞書の単語を知るには、何文字目を聞くか

5個の単語のどれかが選ばれている。正しい単語の文字を一つだけ教えてもらえるとき、最も情報が得られる文字位置を選ぶ。答えが26通りある、誤りのない質問の例。

**入力形式**　候補数 `n≥1` に続き、英大文字3文字の単語を `n` 個。各候補は等確率。出力の `column` は人が読む1始まりの位置、デバッグ表示の `index` は質問列内の0始まりの位置。

**入力例**

```text
5
CAT CAR CAN DOG DOT
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

// 候補数 n≥1 に続き、英大文字3文字の単語を n 個。
// 各候補は等確率。
// 出力の column は人が読む1始まりの位置、デバッグ表示の index は質問列内の0始まりの位置。
int main() {
    std::size_t n;
    if (!(std::cin >> n) || n == 0) return 1;
    std::vector<std::string> words(n);
    for (auto& word : words) {
        if (!(std::cin >> word) || word.size() != 3 ||
            word.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ") != std::string::npos) return 1;
    }

    // 仮説hは単語、質問posは文字位置。整数を返すと、その回答が必ず起きる。
    auto model = [&](std::size_t h, std::size_t pos) {
        return words[h][pos] - 'A';  // 回答番号はAからZに対応する0～25。
    };
    ActiveQuerySelector s(n, 26, model);  // n個の単語を等確率にし、回答は26種類とする。
    const std::array<std::size_t, 3> positions{0, 1, 2};
    const auto r = s.select(positions);  // 単語全体の情報利得が最大になる位置を選ぶ。
    const auto pos = positions[r.best->index];  // 候補3個・期限なしなのでbestがある。
    std::cout << "column=" << pos + 1 << '\n';
    std::cout << r << '\n';  // Resultを直接出力。gainの単位はビット。
}
```

**出力例**

```text
column=3
best={index=2, gain=1.92193, score=1.92193}, evaluated=3, timed_out=false
```

末尾は T、R、N、G の4種類に分かれる。先頭と中央はそれぞれ2種類しかなく、この辞書では末尾を聞くのが最も有利になる。

### 02 誤検知のあるセンサーを選び、実測値で確率を更新する

荷物が軽いか重いかを調べる。センサーAとBでは「重い」と報告する確率が異なる。まずどちらを使うかを決め、次にそのセンサーの実回答を反映する。

**入力形式**　軽い・重い荷物の事前重み2個（非負、合計が正）。次の2行はA・Bの順に「軽いとき、重いときに1を返す確率」（各0～1）。最後に、選んだ機器から届いた実回答 `0` または `1`。

**入力例**

```text
1 3
0.4 0.6
0.1 0.9
1
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <algorithm>
#include <array>
#include <cstddef>
#include <iostream>

// 軽い・重い荷物の事前重み2個（非負、合計が正）。
// 次の2行はA・Bの順に「軽いとき、重いときに1を返す確率」（各0～1）。
// 最後に、選んだ機器から届いた実回答 0 または 1。
int main() {
    std::array<double, 2> prior{};
    std::array<std::array<double, 2>, 2> positive{};
    int y;
    if (!(std::cin >> prior[0] >> prior[1]) || prior[0] < 0 || prior[1] < 0 ||
        std::max(prior[0], prior[1]) == 0) return 1;
    for (auto& row : positive) {
        for (double& p : row) {
            if (!(std::cin >> p) || p < 0 || p > 1) return 1;
        }
    }
    if (!(std::cin >> y) || (y != 0 && y != 1)) return 1;

    // doubleは「回答1が出る確率」。モデル内で乱数を引く必要はない。
    auto model = [&](std::size_t h, std::size_t sensor) { return positive[sensor][h]; };
    // 軽い・重いの相対重みは内部で正規化される。
    ActiveQuerySelector s(prior, 2, model);
    const std::array<std::size_t, 2> sensors{0, 1};
    const auto r = s.select(sensors);  // 両機器を同じ事前分布で比較する。
    const auto sensor = sensors[r.best->index];  // 実際に使うのはこのセンサー。
    std::cout << "sensor=" << (sensor == 0 ? 'A' : 'B') << '\n';

    // 全仮説で不可能なら更新失敗。
    if (!s.observe(sensor, static_cast<std::size_t>(y))) {
        std::cout << "inconsistent\n";
        return 0;
    }
    std::cout << "p_heavy=" << s.weights()[1] << '\n';  // 更新後の「重い」仮説の重み。
}
```

**出力例**

```text
sensor=B
p_heavy=0.964286
```

Bで1が出たとき、軽い場合の重みは $1\times 0.1$、重い場合は $3\times 0.9$ に比例する。後者の確率は $2.7/2.8$ になる。

### 03 陶器の産地を知りたいときと、一つだけ言い当てたいとき

4種類の作品見本は年代順に並んでいる。年代の境界について1問聞けるが、提出するのは産地。同じ産地の見本が複数ある。産地全体の不確かさを減らす選び方と、最終回答の正答率を上げる選び方を同じ入力で比較する。

**入力形式**　見本0～3について、1行目に事前重み4個、2行目に整数の産地IDを4個。重みは非負で合計が正。質問 `q` は「年代順の番号が `q` 以上か」。

**入力例**

```text
1 4 3 2
10 20 10 30
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <algorithm>
#include <array>
#include <cstddef>
#include <iostream>

// 見本0～3について、1行目に事前重み4個、2行目に整数の産地IDを4個。
// 重みは非負で合計が正。
// 質問 q は「年代順の番号が q 以上か」。
int main() {
    std::array<double, 4> prior{};
    std::array<int, 4> origin{};
    for (auto& w : prior) {
        if (!(std::cin >> w) || w < 0) return 1;
    }
    if (*std::max_element(prior.begin(), prior.end()) == 0) return 1;
    for (auto& id : origin) {
        if (!(std::cin >> id)) return 1;
    }

    // 年代についての確定回答。
    auto model = [](std::size_t h, std::size_t q) { return h >= q; };
    auto label = [&](std::size_t h) { return origin[h]; };  // 同じ整数の見本は同じ産地。
    ActiveQuerySelector s(prior, 2, model);  // 発見頻度に比例する事前分布を使う。
    const std::array<std::size_t, 3> cuts{1, 2, 3};

    const auto info = s.select_for_target(cuts, label);  // 産地の情報量を増やす質問。
    // 産地を一つ答えたときの正答率を上げる質問。
    const auto hit = s.select_for_accuracy(cuts, label);
    // 選択位置を境界に戻し、産地の情報利得をビットで表示。
    std::cout << "info_cut=" << cuts[info.best->index] << " bits=" << info.best->gain << '\n';
    // こちらは質問前からの正答率の増分。
    std::cout << "hit_cut=" << cuts[hit.best->index] << " gain=" << hit.best->gain << '\n';
}
```

**出力例**

```text
info_cut=3 bits=0.721928
hit_cut=2 gain=0.3
```

境界3を聞くと産地30かどうかが確定する。一方、境界2なら「いいえ」で産地20、「はい」で産地10を答えると重み7/10が当たる。質問前の正答率4/10からの増分は0.3、すなわち30パーセントポイントである。

### 04 来客数を予測するため、どの指標を確認するか

明日の混雑を4段階で想定し、各段階での来客数は分かっている。「混雑がこの段階以上か」を1回確認してから来客数を予測する。人数を大きく外すほど強く罰する二乗誤差を使う。

**入力形式**　混雑段階0～3での来客数4個（有限、非負）、選ばれた境界への実回答0または1。4段階は等確率。

**入力例**

```text
40 42 44 80
0
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>
#include <numeric>

// 混雑段階0～3での来客数4個（有限、非負）、選ばれた境界への実回答0または1。
// 4段階は等確率。
int main() {
    std::array<double, 4> visitors{};
    for (auto& x : visitors) {
        if (!(std::cin >> x) || x < 0) return 1;
    }
    int y;
    if (!(std::cin >> y) || (y != 0 && y != 1)) return 1;

    // 指標qの真偽を返す。
    auto model = [](std::size_t h, std::size_t q) { return h >= q; };
    auto value = [&](std::size_t h) { return visitors[h]; };  // 推定したいのは人数。
    ActiveQuerySelector s(4, 2, model);  // 4シナリオ、二択の質問。
    const std::array<std::size_t, 3> cuts{1, 2, 3};
    // 期待二乗誤差が最も減る質問を選ぶ。
    const auto r = s.select_for_squared_error(cuts, value);
    const auto q = cuts[r.best->index];  // indexを実際の境界に戻す。
    // 実回答を一度だけ反映する。
    if (!s.observe(q, static_cast<std::size_t>(y))) return 1;

    const auto weight = s.weights();  // この更新後の分布で、最終的な予測人数を計算する。
    const double estimate = std::inner_product(weight.begin(), weight.end(), visitors.begin(), 0.0);
    std::cout << "cut=" << q << " expected_visitors=" << estimate << '\n';
}
```

**出力例**

```text
cut=3 expected_visitors=42
```

80人のケースだけを分ける境界3を選ぶ。実回答が0なら、残る3ケースの予測人数は平均の42人。質問の `gain` の単位は人²だが、最後の予測値の単位は人である。

### 05 積み残しと空きスペースの損失から、配車前の確認を選ぶ

荷物が3、6、9、12個のいずれかで、小・中・大のどの車を送るかを決める。車の空きと積み残しの損失が異なる。荷物の個数を正確に当てる必要はなく、選ぶ車が適切ならよい。

**入力形式**　空き1個当たりの損失、積み残し1個当たりの損失（いずれも有限・非負）、選んだ確認への実回答0または1。質問値は荷物数の下限。候補シナリオは等確率。

**入力例**

```text
1 5 1
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>
#include <limits>

// 空き1個当たりの損失、積み残し1個当たりの損失（いずれも有限・非負）、選んだ確認への実回答0または1。
// 質問値は荷物数の下限。
// 候補シナリオは等確率。
int main() {
    double spare, missing;
    int y;
    if (!(std::cin >> spare >> missing >> y) || spare < 0 || missing < 0 ||
        (y != 0 && y != 1)) return 1;
    const std::array loads{3, 6, 9, 12};
    const std::array capacities{4, 8, 12};
    const std::array questions{6, 10};

    // 質問は荷物数がq以上か。
    auto model = [&](std::size_t h, int q) { return loads[h] >= q; };
    // 第1引数は最終行動の値、第2引数は真の仮説。
    auto loss = [&](int capacity, std::size_t h) {
        const int free_slots = capacity - loads[h];
        return free_slots >= 0 ? spare * free_slots : missing * (-free_slots);
    };
    ActiveQuerySelector s(loads.size(), 2, model);  // 仮説の数は荷物数シナリオの個数。
    // 質問費用は省略すると0。
    const auto r = s.select_for_decision(questions, capacities, loss);
    // 戻り値が指すのは車の位置ではなく質問の位置。
    const int q = questions[r.best->index];
    // 選んだ質問への実回答を反映する。
    if (!s.observe(q, static_cast<std::size_t>(y))) return 1;

    const auto weights = s.weights();  // 事後確率を使って実際に送る車を決める。
    int chosen = capacities.front();
    double lowest = std::numeric_limits<double>::infinity();
    for (int capacity : capacities) {
        double risk = 0;
        for (std::size_t h = 0; h < loads.size(); ++h) risk += weights[h] * loss(capacity, h);
        if (risk < lowest) {
            chosen = capacity;
            lowest = risk;
        }
    }
    std::cout << "ask_at_least=" << q << " send_capacity=" << chosen << '\n';
}
```

**出力例**

```text
ask_at_least=6 send_capacity=12
```

入力例では「6個以上か」を聞く。はいなら6・9・12個が等確率で残り、積み残しの損失が重いため12個積める車を選ぶ。ライブラリは質問を選び、サンプル後半が実際の配車を決めている。

### 06 有料検査を依頼するか、そのまま仕分けるか

封筒に壊れ物が入っているかを確かめたい。精密検査と簡易検査で誤判定率も料金も違う。壊れ物を普通扱いする損失が大きいので、最も精密な検査が常に得とは限らない。

**入力形式**　精密検査・簡易検査の料金（この順に有限・非負）。壊れ物と普通品は等確率。検査なしを基準スコア0とする。

**入力例**

```text
0.8 0.05
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>

// 精密検査・簡易検査の料金（この順に有限・非負）。
// 壊れ物と普通品は等確率。
// 検査なしを基準スコア0とする。
int main() {
    std::array<double, 2> fee{};
    if (!(std::cin >> fee[0] >> fee[1]) || fee[0] < 0 || fee[1] < 0) return 1;
    const std::array accuracy{1.0, 0.9};
    const std::array<std::size_t, 2> tests{0, 1};
    const std::array<bool, 2> padded{false, true};

    auto model = [&](std::size_t h, std::size_t t) {  // 回答1は「壊れ物」の報告。
        return h == 1 ? accuracy[t] : 1.0 - accuracy[t];
    };
    auto loss = [](bool pad, std::size_t h) {  // 行動は梱包を強化するかどうか。
        if (pad == (h == 1)) return 0.0;
        return pad ? 2.0 : 6.0;
    };
    auto cost = [&](std::size_t t) { return fee[t]; };  // 梱包損失と同じ単位の検査料金。
    ActiveQuerySelector s(2, 2, model);  // 仮説2個、各機器は二値確率を返す。
    // score = 生の利得 − 料金。
    const auto r = s.select_for_decision(tests, padded, loss, cost);
    if (r.best->score <= 0) {  // 聞かない方が同等以上なら、利用側で中止する。
        std::cout << "skip\n";
    } else {
        std::cout << "test=" << tests[r.best->index] << '\n';  // 0は精密、1は簡易。
        std::cout << *r.best << '\n';  // Choice単体でもgainとscoreを確認できる。
    }
}
```

**出力例**

```text
test=1
{index=1, gain=0.6, score=0.55}
```

無検査の最小期待損失は1。簡易検査なら誤判定による期待損失が0.4になり、料金を引いた改善は0.55。両方の料金を2に変えると出力は `skip` になる。

### 07 表示が初めて変わった版を、残り手数から逆算して探す

アプリの版1～4のどこかで文字の表示が変わり、それ以降はずっと新表示だとする。好きな版を一つ起動して旧表示か新表示かを確認できる。起動回数が限られるとき、最後に変更版を当てる確率を最大にする。

**入力形式**　起動できる回数 `D`（1～3）と実演用の真の変更版（1～4）。実演用の値は、ライブラリが質問を選んだ後の回答にだけ使う。

**入力例**

```text
2 3
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <algorithm>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <vector>

// 起動できる回数 D（1～3）と実演用の真の変更版（1～4）。
// 実演用の値は、ライブラリが質問を選んだ後の回答にだけ使う。
int main() {
    std::size_t turns, actual;
    if (!(std::cin >> turns >> actual) || turns < 1 || turns > 3 || actual < 1 || actual > 4) return 1;
    // 新表示なら1。
    auto model = [](std::size_t h, std::size_t version) { return h + 1 <= version; };
    auto label = [](std::size_t h) { return h + 1; };  // 提出したいラベルは変更版1～4。
    ActiveQuerySelector s(4, 2, model);  // 各変更版の事前確率は1/4。
    std::vector<std::size_t> versions{1, 2, 3};

    while (turns > 0) {
        // 今回を含む残り手数。
        const auto plan = s.select_for_accuracy_plan(versions, label, turns);
        // 期限なしで未使用候補があるので最初の質問が得られる。
        const auto i = plan.best->index;
        const auto version = versions[i];
        // turnsはこの結果が評価した深さ。
        std::cout << "version=" << version << " " << plan << '\n';

        const std::size_t y = actual <= version;
        // 実機ならここで届いた新旧表示を反映する。
        if (!s.observe(version, y)) return 1;
        versions.erase(versions.begin() + static_cast<std::ptrdiff_t>(i));
        --turns;
    }
    const auto weights = s.weights();  // 最終的に最も重い仮説を提出する。
    const auto best = std::max_element(weights.begin(), weights.end());
    std::cout << "guess=" << 1 + std::distance(weights.begin(), best) << '\n';
}
```

**出力例**

```text
version=2 best={index=1, gain=0.75, score=0.75}, evaluated=3, timed_out=false, turns=2
version=3 best={index=1, gain=0.5, score=0.5}, evaluated=2, timed_out=false, turns=1
guess=3
```

最初に版2を調べると2候補ずつに分かれる。旧表示なら次は版3、新表示なら版1を起動して特定できる。最初の `gain` は2回を使い終えた時点の改善である。

### 08 同じ場所を何回撮れば、色を当てやすくなるか

台紙は白か黒。1枚ごとのカメラ判定は80%正しく、台紙の色が決まれば撮影ごとの誤りは独立とする。同じ機器で何枚か撮影する価値を、1枚だけの場合と比較する。

**入力形式**　撮影済み判定を `0`（白）と `1`（黒）の文字列で与える。長さ1～5。撮影前の2色は等確率。

**入力例**

```text
110
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

// 撮影済み判定を 0（白）と 1（黒）の文字列で与える。
// 長さ1～5。
// 撮影前の2色は等確率。
int main() {
    std::string readings;
    if (!(std::cin >> readings) || readings.size() > 5 ||
        readings.find_first_not_of("01") != std::string::npos) return 1;

    // 黒を報告する確率。
    auto model = [](std::size_t h, int) { return h == 1 ? 0.8 : 0.2; };
    auto label = [](std::size_t h) { return h; };  // 目的は最終的な色の正答率。
    ActiveQuerySelector s(2, 2, model);  // 仮説2色、回答2色。
    // 同じ機器でも別の撮影機会を別位置に置く。
    const std::vector<int> exposures(readings.size(), 0);
    // 1枚で得られる正答率の改善。
    const auto one = s.select_for_accuracy(exposures, label);
    // 全枚数での改善。
    const auto all = s.select_for_accuracy_plan(exposures, label, exposures.size());
    const auto shots = all.turns;  // この計画の利得が何枚分の評価かを示す。
    const double single_gain = one.best->gain;  // 1枚だけでの正答率の改善。
    const double total_gain = all.best->gain;  // 全枚数を撮り終えたときの改善。
    std::cout << "shots=" << shots << " one_gain=" << single_gain
              << " all_gain=" << total_gain << '\n';

    for (char c : readings) {
        const auto y = static_cast<std::size_t>(c - '0');
        // 同じ質問値0でも、独立な新しい実測なら1枚ごとに更新。
        if (!s.observe(0, y)) return 1;
    }
    std::cout << "p_black=" << s.weights()[1] << '\n';  // 今回の実測後の確率。
}
```

**出力例**

```text
shots=3 one_gain=0.3 all_gain=0.396
p_black=0.8
```

3枚の多数決が正しい確率は0.896なので、事前の0.5からの改善は0.396。一方、実際の `110` から得る黒の事後確率は0.8。全観測パターンにわたる平均と、今回だけの結果を区別できる。

### 09 到着時刻の予測から「早い・定刻・遅い」の回答を作る

バスの到着時刻の候補が3個ある。案内板は正確な時刻を表示せず、基準時刻との差を三つの帯に分けて表示する。どちらの基準時刻で案内板を読むと時刻を識別しやすいかを選ぶ。

**入力形式**　到着分3個、候補となる基準の分2個。いずれも0～59。測定誤差は −1、0、+1 分がそれぞれ確率0.25、0.50、0.25。

**入力例**

```text
10 13 16
11 30
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>

// 到着分3個、候補となる基準の分2個。
// いずれも0～59。
// 測定誤差は −1、0、+1 分がそれぞれ確率0.25、0.50、0.25。
int main() {
    std::array<int, 3> arrival{};
    std::array<int, 2> reference{};
    for (auto& t : arrival) {
        if (!(std::cin >> t) || t < 0 || t > 59) return 1;
    }
    for (auto& t : reference) {
        if (!(std::cin >> t) || t < 0 || t > 59) return 1;
    }

    // すべての測定値を含む、昇順の半開区間の境界。
    const std::array edges{-61, -1, 2, 61};
    // hは真の到着時刻の番号、baseは読む基準時刻。
    auto model = [&](std::size_t h, int base) {
        auto log_mass = [&](int lo, int hi) {  // ライブラリから渡る区間は両端を含む。
            const std::array probabilities{0.25, 0.5, 0.25};
            double mass = 0;
            for (int noise = -1; noise <= 1; ++noise) {
                const int delay = arrival[h] + noise - base;
                if (lo <= delay && delay <= hi)
                    mass += probabilities[static_cast<std::size_t>(noise + 1)];
            }
            return mass > 0 ? std::log(mass) : -std::numeric_limits<double>::infinity();
        };
        // 自然対数から3回答の通常確率に戻す。
        return active_query::integer_bands(edges, log_mass);
    };
    ActiveQuerySelector s(arrival.size(), 3, model);  // 3回答は早い・定刻・遅いの順。
    const auto r = s.select(reference);  // 到着時刻についての情報利得を比べる。
    // 選択結果。
    std::cout << "reference=" << reference[r.best->index] << " bits=" << r.best->gain << '\n';
}
```

**出力例**

```text
reference=11 bits=0.73982
```

定刻の帯 `[-1,2)` には差が −1、0、1 分の場合が入る。境界2は「遅い」側。基準30分ではどの仮説でも「早い」になり、3候補を区別できない。区間外の確率が残るような境界を渡すと、予測全体の和が1にならない。

### 10 温度計の連続値から、どの箱に近いかを推定する

保管箱の設定温度は18、20、23度のどれか。温度計は小数で読むので、実測値を整数の回答番号に変換せずに重みを更新したい。正規分布の誤差モデルでは、設定温度から遠いほど尤度が下がる。

**入力形式**　実測温度と誤差の標準偏差（正）。この例ではどちらも有限で、絶対値が100以内、標準偏差は0.1以上。

**入力例**

```text
20.5 1
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <numeric>

// 実測温度と誤差の標準偏差（正）。
// この例ではどちらも有限で、絶対値が100以内、標準偏差は0.1以上。
int main() {
    double reading, sigma;
    if (!(std::cin >> reading >> sigma) || sigma < 0.1 || sigma > 100 || std::abs(reading) > 100) return 1;
    const std::array temperatures{18.0, 20.0, 23.0};

    // 今回は質問を選ばず、外部の実測だけを使う。
    auto only_answer = [](std::size_t, int) { return 0; };
    // 回答枠1個で仮説の分布を保持する。
    ActiveQuerySelector s(temperatures.size(), 1, only_answer);
    auto log_like = [&](std::size_t h) {  // 仮説hのもとで今回の実測が得られる対数尤度。
        const double z = (reading - temperatures[h]) / sigma;
        return -0.5 * z * z;  // 自然対数。全仮説で同じ定数は比で消えるため省略できる。
    };
    if (!s.observe_log_likelihood(log_like)) return 1;  // 実測1件につき1回だけ反映する。

    const auto w = s.weights();  // 仮説順の事後確率で推定温度を平均する。
    const double estimate = std::inner_product(w.begin(), w.end(), temperatures.begin(), 0.0);
    std::cout << std::fixed << std::setprecision(3) << "mean=" << estimate << '\n';
}
```

**出力例**

```text
mean=20.045
```

`z` は「観測値と真の候補の差が、普段の誤差何個分か」を表す。この入力では18度と23度は実測値から等距離で、20度が最も有力になる。

### 11 単独では情報のない二つのランプを一緒に読む

ある設定では二つのランプが同じ色になりやすく、別設定では逆になりやすい。各ランプだけを見ると、どちらの設定でも半々。片方だけを読む方法と、同時に記録して組で読む方法を比較する。

**入力形式**　実測した二つのランプの値（各0または1）。設定0・1は等確率。同じ色になる確率は設定0で0.9、設定1で0.1。

**入力例**

```text
0 0
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>

// 実測した二つのランプの値（各0または1）。
// 設定0・1は等確率。
// 同じ色になる確率は設定0で0.9、設定1で0.1。
int main() {
    int left, right;
    if (!(std::cin >> left >> right) || (left != 0 && left != 1) || (right != 0 && right != 1)) return 1;

    const std::array methods{0, 1};  // 0は左だけ、1は同時に二つ読む。
    auto model = [](std::size_t h, int method) {  // 各行は4通りの回答の同時確率。
        if (method == 0) return std::array{0.5, 0.5, 0.0, 0.0};
        const double same = h == 0 ? 0.45 : 0.05;
        const double different = h == 0 ? 0.05 : 0.45;
        return std::array{same, different, different, same};  // 00、01、10、11の順。
    };
    // 回答の少ない方法も、使わない枠を0で埋めてKを合わせる。
    ActiveQuerySelector s(2, 4, model);
    const auto r = s.select(methods);  // 設定について情報を持つ読み方を選択する。
    // このモデルでは二つ同時の方法が選ばれる。
    const int method = methods[r.best->index];
    const int code = method == 0 ? left : 2 * left + right;
    // 相関のある1組は1件として更新。
    if (!s.observe(method, static_cast<std::size_t>(code))) return 1;
    // 観測後の設定確率。
    std::cout << "method=" << method << " p_setting0=" << s.weights()[0] << '\n';
}
```

**出力例**

```text
method=1 p_setting0=0.9
```

`00` の尤度は設定0で0.45、設定1で0.05なので、設定0の事後確率は0.9になる。二つを独立な観測として扱うと、この相関から得られる情報を取りこぼす。

### 12 読み取り失敗も一つの観測として、印字方式を見分ける

印刷済みラベルに使われたインクはA・Bのどちらか。読み取り器が「不明」を返す頻度もインクによって異なる。白・黒・不明の3回答をそのままモデル化し、どの照明で読めばインクの種類を判別しやすいかを選ぶ。

**入力形式**　インクA・Bの事前重み（どちらも正）と、選んだ照明での回答番号（白0、黒1、不明2）。

**入力例**

```text
1 1 2
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>

// インクA・Bの事前重み（どちらも正）と、選んだ照明での回答番号（白0、黒1、不明2）。
int main() {
    std::array<double, 2> prior{};
    std::size_t y;
    if (!(std::cin >> prior[0] >> prior[1] >> y) || prior[0] <= 0 || prior[1] <= 0 || y > 2) return 1;

    using Row = std::array<double, 3>;
    const std::array<std::array<Row, 2>, 2> table{{
        {Row{0.25, 0.25, 0.50}, Row{0.25, 0.25, 0.50}},
        {Row{0.45, 0.45, 0.10}, Row{0.05, 0.05, 0.90}}
    }};
    auto model = [&](std::size_t h, std::size_t light) -> const Row& {
        // 仮説・照明から白、黒、不明の順の確率を返す。表はsより長く生存。
        return table[light][h];
    };
    ActiveQuerySelector s(prior, 3, model);  // 「不明」にも回答番号2を割り当てる。
    const std::array<std::size_t, 2> lights{0, 1};
    // 白黒の差と読み取り不能の頻度を両方含めて採点する。
    const auto r = s.select(lights);
    const auto light = lights[r.best->index];  // 入力yは選ばれた照明に対する実回答。
    if (!s.observe(light, y)) {  // 不明も有効な観測。全仮説で確率0の場合だけ失敗する。
        std::cout << "inconsistent\n";
        return 0;
    }
    // 事後のインクBの確率。
    std::cout << "light=" << light << " p_B=" << s.weights()[1] << '\n';
}
```

**出力例**

```text
light=1 p_B=0.9
```

照明1で「不明」が出る確率はAの0.1に対してBは0.9。そのため「不明」と報告されたこと自体が、Bを支持する観測になる。

### 13 大量のアンケート項目を、標本で絞ってから精査する

好みの水準を0～31の整数で表す。「商品レベルがいくつまでなら好むか」を探るために、多数の境界から次の質問を選ぶ。共通の少数標本で候補を絞った結果を、この小さな例では全候補評価とも比較する。

**入力形式**　水準数 `n`（2～500）、粗評価の標本予算 `S≥1`、精査候補数 `F≥1`、乱数の初期シード。候補境界は1～`n-1`。

**入力例**

```text
32 6 3 42
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <cstddef>
#include <iostream>
#include <numeric>
#include <random>
#include <vector>

// 水準数 n（2～500）、粗評価の標本予算 S≥1、精査候補数 F≥1、乱数の初期シード。
// 候補境界は1～n-1。
int main() {
    std::size_t n, samples, finalists;
    unsigned seed;
    if (!(std::cin >> n >> samples >> finalists >> seed) ||
        n < 2 || n > 500 || samples == 0 || finalists == 0) return 1;
    std::vector<std::size_t> cuts(n - 1);
    std::iota(cuts.begin(), cuts.end(), std::size_t{1});
    std::mt19937 rng(seed);

    // 好みが境界以上なら1。
    auto model = [](std::size_t h, std::size_t cut) { return h >= cut; };
    ActiveQuerySelector s(n, 2, model);  // 好みの各水準に同じ初期重みを置く。
    // 乱数器は参照で渡す。
    const auto fast = s.select_screened(cuts, samples, finalists, rng);
    // 比較用。本番で高速化したいときはこの全評価を省ける。
    const auto exact = s.select(cuts);
    if (!fast.best) {  // 将来期限を設定した場合、最初の候補すら完了しないことがある。
        std::cout << "no finished candidate\n";
        return 0;
    }
    // 質問値。
    std::cout << "shortlist=" << cuts[fast.best->index] << " exact=" << cuts[exact.best->index] << '\n';
    std::cout << fast << '\n';  // screenedは粗評価件数、evaluatedは精査完了件数。
    if (fast.approximate()) {  // 精査前の時間切れでは返却した利得も概算。
        std::cout << "sample estimate only\n";
    // 利得は精査済み、候補の一部は未精査。
    } else if (fast.screened > 0 && fast.evaluated < cuts.size()) {
        std::cout << "some questions not refined\n";
    }
}
```

**出力例**

```text
shortlist=15 exact=16
best={index=14, gain=0.99718, score=0.99718}, evaluated=3, timed_out=false, screened=31, approximate=false
some questions not refined
```

`approximate=false` は、この完走例で返した候補の利得が全仮説による値だと示す。候補選抜は標本によるため、全候補で最適な境界を取りこぼすことはある。

### 14 画面の応答期限を守り、評価が間に合わなければ既定質問を使う

対話画面は、返答時刻までに次の質問を表示する必要がある。1回の評価に使える時間と、画面全体で共有する絶対期限の早い方を使う。完了候補がないときは先頭の質問を使う。

**入力形式**　1回当たりの予算（マイクロ秒）、画面に残った時間（ミリ秒）、候補数 `m`、続いて `m` 個の境界（1～7）。時間は0～100万、`m` は0～7。0マイクロ秒にすると期限切れを再現できる。

**入力例**

```text
0 50 3
5 2 4
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <chrono>
#include <cstddef>
#include <iostream>
#include <vector>

// 1回当たりの予算（マイクロ秒）、画面に残った時間（ミリ秒）、候補数 m、続いて m 個の境界（1～7）。
// 時間は0～100万、m は0～7。
// 0マイクロ秒にすると期限切れを再現できる。
int main() {
    long long per_call_us, remaining_ms;
    std::size_t m;
    if (!(std::cin >> per_call_us >> remaining_ms >> m) || per_call_us < 0 || per_call_us > 1000000 ||
        remaining_ms < 0 || remaining_ms > 1000000 || m > 7) return 1;
    std::vector<std::size_t> cuts(m);
    for (auto& q : cuts) {
        if (!(std::cin >> q) || q < 1 || q > 7) return 1;
    }

    // 8仮説への確定質問。
    auto model = [](std::size_t h, std::size_t q) { return h >= q; };
    ActiveQuerySelector s(8, 2, model);  // 0～7の水準を区別する。
    decltype(s)::Options opt;  // 既定では相対予算も絶対期限も無制限。
    opt.time_limit_us = per_call_us;  // 1回のselectに与えるマイクロ秒。
    // 共通期限。
    opt.deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(remaining_ms);
    const auto r = s.select(cuts, opt);  // 先に到達した方の期限で中断する。
    std::cout << r << '\n';  // timed_outとbestの有無は別に読める。
    // 期限切れでも、完了した候補があればその結果を使える。
    if (r.timed_out && r.evaluated > 0) {
        std::cout << "using partial result\n";
    }
    if (cuts.empty()) {
        std::cout << "no question\n";  // 空列ではフォールバック位置も参照できない。
    } else {
        const auto i = r.index_or(0);  // 結果がなければ、利用側で決めた位置0を返す。
        std::cout << "show=" << cuts[i] << '\n';
    }
}
```

**出力例**

```text
best=none, evaluated=0, timed_out=true
show=5
```

この入力では `best=none` のまま相対期限に到達するので、質問値5を表示する。候補列そのものが空なら `timed_out=false` で `no question` となる。正の短い予算では完了件数が実行環境に依存する。

### 15 ロットが替わるたびに、過去の観測を引き継がず検査をやり直す

倉庫ではロットごとに、品物の棚段の事前分布が異なる。ロット内で質問に答えが出たら重みを絞り、次のロットを始めるときだけ新しい重みに戻す。棚の段数もロットごとに変えられる。

**入力形式**　ロット数。各ロットは段数 `n`（2～100）、`n` 個の正の重み、実演用の真の段番号（0始まり）を順に与える。

**入力例**

```text
2
4 4 2 1 1 0
3 1 1 5 2
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <cstddef>
#include <iostream>
#include <numeric>
#include <vector>

// ロット数。
// 各ロットは段数 n（2～100）、n 個の正の重み、実演用の真の段番号（0始まり）を順に与える。
int main() {
    int lots;
    if (!(std::cin >> lots) || lots < 1) return 1;
    // 段数が変わっても使える質問。
    auto model = [](std::size_t h, std::size_t q) { return h >= q; };
    ActiveQuerySelector s(1, 2, model);  // 各ロットの実際の分布はresetで設定する。

    for (int batch = 0; batch < lots; ++batch) {
        std::size_t n, actual;
        if (!(std::cin >> n) || n < 2 || n > 100) return 1;
        std::vector<double> prior(n);
        for (auto& w : prior) {
            if (!(std::cin >> w) || w <= 0) return 1;
        }
        if (!(std::cin >> actual) || actual >= n) return 1;

        s.reset(prior);  // 前ロットの証拠を捨て、仮説数も今回のnに更新する。
        std::vector<std::size_t> cuts(n - 1);
        std::iota(cuts.begin(), cuts.end(), std::size_t{1});
        const auto r = s.select(cuts);  // 新しい事前分布で質問を選ぶ。
        const auto q = cuts[r.best->index];  // 期限なし・非空なので質問が得られる。
        // 本番ではactualの比較を実回答に替える。
        if (!s.observe(q, actual >= q)) return 1;
        const auto w = s.weights();  // このビューを次ロットのresetまで持ち越さない。
        std::cout << "lot=" << batch + 1 << " cut=" << q << " p_actual=" << w[actual] << '\n';
    }
}
```

**出力例**

```text
lot=1 cut=1 p_actual=1
lot=2 cut=2 p_actual=1
```

1ロット目では境界1が確率を半々に分ける。2ロット目には段番号3は存在せず、最後の段を切り分ける境界2が選ばれる。

### 16 矛盾したスキャンが混じる記録から、失敗した更新だけを検出する

2ビットのタグ番号を読み取る。確定したビットを後から逆に読むことは、ここで採用した誤りなしのモデルでは不可能。矛盾が来た時点を報告し、それまでに得た推定を利用する。

**入力形式**　記録件数、続いて `bit y` の組。`bit` は下位0または上位1、`y` は読み取った0または1。この例は失敗した記録を採用せず次へ進む。

**入力例**

```text
3
0 1
0 0
1 1
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <cstddef>
#include <iostream>

// 記録件数、続いて bit y の組。
// bit は下位0または上位1、y は読み取った0または1。
// この例は失敗した記録を採用せず次へ進む。
int main() {
    int count;
    if (!(std::cin >> count) || count < 0) return 1;
    // 指定ビットの確定値。
    auto model = [](std::size_t h, unsigned bit) { return (h >> bit) & 1u; };
    ActiveQuerySelector s(4, 2, model);  // タグ番号0～3から始める。

    for (int i = 0; i < count; ++i) {
        unsigned bit;
        std::size_t y;
        if (!(std::cin >> bit >> y) || bit > 1 || y > 1) return 1;
        // 全仮説と矛盾すればfalse。分布は更新前のまま。
        const bool accepted = s.observe(bit, y);
        std::cout << "record=" << i + 1 << (accepted ? " accepted" : " rejected") << '\n';
    }
    const auto w = s.weights();  // 元のタグ番号順。棄却した記録は含まれない。
    std::cout << "possible";
    for (std::size_t h = 0; h < w.size(); ++h) if (w[h] > 0) std::cout << ' ' << h;
    std::cout << '\n';
}
```

**出力例**

```text
record=1 accepted
record=2 rejected
record=3 accepted
possible 3
```

第2記録だけが矛盾する。第3記録で上位ビットも1と分かり、最後にはタグ3だけが残る。実機で誤読が普通に起きる場合は、例02のように誤読率もモデルに入れる。

### 17 測定器の恒常的な反転を、対象の状態と同時に推定する

部品の色も、読み取り器の配線が逆かどうかも不明。配線は検査中ずっと同じである。部品を2回読むことと、既知の白い基準板を1回・部品を1回読むことの価値の違いを見る。

**入力形式**　1は黒、0は白。実演用の真の部品色と、配線が反転しているか（通常0、反転1）を入力する。4組の事前確率は等しい。

**入力例**

```text
1 1
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <cstddef>
#include <iostream>
#include <vector>

// 1は黒、0は白。
// 実演用の真の部品色と、配線が反転しているか（通常0、反転1）を入力する。
// 4組の事前確率は等しい。
int main() {
    int color, inverted;
    if (!(std::cin >> color >> inverted) || (color != 0 && color != 1) ||
        (inverted != 0 && inverted != 1)) return 1;
    auto model = [](std::size_t h, int item) {  // hは「色×2＋配線反転」の複合仮説。
        const int true_color = item == 0 ? 0 : static_cast<int>(h / 2);
        // 同じ配線の下では読むたびに同じ向き。
        return true_color ^ static_cast<int>(h % 2);
    };
    // 最終的に当てたいのは部品色だけ。
    auto label = [](std::size_t h) { return h / 2; };
    // 色と反転の4組を保持し、どちらもまだ決め打ちしない。
    ActiveQuerySelector s(4, 2, model);
    std::vector<int> items{0, 1, 1};  // 0は白い基準板。1の二つの位置は部品を読む2機会。
    for (std::size_t left = 2; left > 0; --left) {
        // 残り回数で色を当てる計画。
        const auto r = s.select_for_accuracy_plan(items, label, left);
        const auto i = r.best->index;  // 選ばれた1回分の機会だけを消す。
        const int item = items[i];
        const int y = (item == 0 ? 0 : color) ^ inverted;
        // この機器が実際に示した色。
        if (!s.observe(item, static_cast<std::size_t>(y))) return 1;
        std::cout << (item == 0 ? "reference" : "part") << " reading=" << y << '\n';
        items.erase(items.begin() + static_cast<std::ptrdiff_t>(i));
    }
    const auto weights = s.weights();  // 黒に対応する仮説2・3の事後確率を合計する。
    std::cout << "p_black=" << weights[2] + weights[3] << '\n';
}
```

**出力例**

```text
reference reading=1
part reading=0
p_black=1
```

基準板で配線の向きが分かり、部品色が判明する。2問使えば部品を先に読む順も同点で、入力例では候補順で基準板が先になる。部品だけを同じ配線で何度読んでも、新しい情報は増えない。例08で扱った撮影ごとの独立な誤りとの違いである。

### 18 測定前は粗い区分で採点し、実測後は元の整数値を生かす

二つの計器の読み値は整数。事前の質問比較では「しきい値以上か」だけを予測するが、選んだ計器から実際には元の数値を受け取れる。観測後はその数値が持つ情報をすべて反映する。

**入力形式**　2台の計器のしきい値（各1～6）、選ばれた計器の実測整数（0～6）。3つの製品型は等確率。各計器は型ごとの中心値から −1、0、+1 の誤差を等確率で生じる。

**入力例**

```text
3 5 5
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>

// 2台の計器のしきい値（各1～6）、選ばれた計器の実測整数（0～6）。
// 3つの製品型は等確率。
// 各計器は型ごとの中心値から −1、0、+1 の誤差を等確率で生じる。
int main() {
    std::array<int, 2> cut{};
    int raw;
    if (!(std::cin >> cut[0] >> cut[1] >> raw) || raw < 0 || raw > 6 ||
        cut[0] < 1 || cut[0] > 6 || cut[1] < 1 || cut[1] > 6) return 1;
    const std::array<std::array<int, 3>, 2> centers{{{1, 3, 5}, {2, 3, 4}}};
    const std::array<std::size_t, 2> meters{0, 1};
    auto model = [&](std::size_t h, std::size_t m) {  // 二値に圧縮した事前の採点モデル。
        int hits = 0;
        for (int e = -1; e <= 1; ++e) hits += centers[m][h] + e >= cut[m];
        // 回答1の確率。ここではまだ観測を反映しない。
        return static_cast<double>(hits) / 3;
    };
    ActiveQuerySelector s(3, 2, model);  // 3つの製品型、計画時は2回答。
    const auto r = s.select(meters);  // 粗い回答の情報利得で機器を選択する。
    const auto m = meters[r.best->index];  // 生データを入手できた機器。
    auto log_like = [&](std::size_t h) {  // 生の整数rawが出る確率の自然対数。
        if (std::abs(raw - centers[m][h]) <= 1) return -std::log(3.0);
        return -std::numeric_limits<double>::infinity();  // この型で出ない生値。
    };
    // 既に生値を反映するため同じ測定をobserveで重ねない。
    if (!s.observe_log_likelihood(log_like)) {
        std::cout << "impossible\n";
        return 0;
    }
    const auto w = s.weights();  // 生値による更新後の型別確率。
    std::cout << "meter=" << m << " p_types=" << w[0] << ' ' << w[1] << ' ' << w[2] << '\n';
}
```

**出力例**

```text
meter=0 p_types=0 0 1
```

この例の5は計器0で型2からだけ発生する。「しきい値3以上」だけなら型1にも可能性が残る。事前の選択目的はあくまで二値に要約した観測の情報利得である。

### 19 地図上で調べる長方形を一つ選ぶ

3×3の地図に小物が一つ落ちている。地面を調べると「指定した長方形の中にあるか」が分かる。場所ごとの落としやすさを入力し、座標と名前を持つ3個の候補区域から一つを選ぶ。

**入力形式**　3行×3列の非負の重み。行は上から、列は左から読み、合計は正とする。座標は0始まり。

**入力例**

```text
1 0 0
2 2 0
1 1 1
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <algorithm>
#include <array>
#include <cstddef>
#include <iostream>
#include <string>

struct Area {
    std::string name;
    int top, left, bottom, right;
};

// 3行×3列の非負の重み。
// 行は上から、列は左から読み、合計は正とする。
// 座標は0始まり。
int main() {
    std::array<double, 9> prior{};
    for (auto& w : prior) {
        if (!(std::cin >> w) || w < 0) return 1;
    }
    if (*std::max_element(prior.begin(), prior.end()) == 0) return 1;
    const std::array areas{
        Area{"top", 0, 0, 0, 2},
        Area{"left", 0, 0, 2, 0},
        Area{"bottom", 2, 0, 2, 2}
    };
    // 仮説番号を行・列に戻して質問に答える。
    auto inside = [](std::size_t h, const Area& a) {
        const int row = static_cast<int>(h / 3);
        const int col = static_cast<int>(h % 3);
        return a.top <= row && row <= a.bottom && a.left <= col && col <= a.right;
    };
    ActiveQuerySelector s(prior, 2, inside);  // 重み0は落ちている可能性のないマス。
    const auto r = s.select(areas);  // 長方形の構造体そのものを質問として渡せる。
    // 質問列から取り出して初めて名前や座標が分かる。
    const Area& best = areas[r.best->index];
    // 利得は区域面積でなく確率で決まる。
    std::cout << best.name << " bits=" << r.best->gain << '\n';
}
```

**出力例**

```text
left bits=1
```

左列に全重み8のうち4が載るので、「中」「外」が半々に分かれる。重みの偏った地図では、面積が等しい長方形でも質問の価値は異なる。

### 20 個数と作業時間の二つの予測を同時に改善する

作業計画で、注文個数も所要時間も予測したい。どちらを外すかで損失の重みが異なる。各質問について二つの二乗誤差の減少を求め、あらかじめ決めた重みで合計する。

**入力形式**　個数の二乗誤差、時間の二乗誤差に掛ける係数を順に2個。ともに有限・非負で少なくとも一方は正。4シナリオは等確率。

**入力例**

```text
1 0.05
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>

// 個数の二乗誤差、時間の二乗誤差に掛ける係数を順に2個。
// ともに有限・非負で少なくとも一方は正。
// 4シナリオは等確率。
int main() {
    double count_weight, time_weight;
    if (!(std::cin >> count_weight >> time_weight) || count_weight < 0 || time_weight < 0 ||
        (count_weight == 0 && time_weight == 0)) return 1;
    const std::array counts{1.0, 1.0, 5.0, 5.0};
    const std::array minutes{10.0, 30.0, 10.0, 30.0};
    const std::array questions{0, 1};
    auto model = [](std::size_t h, int q) {  // 質問0は大口か、質問1は長時間かを教える。
        return q == 0 ? h >= 2 : h % 2 == 1;
    };
    auto count = [&](std::size_t h) { return counts[h]; };  // 一つ目の推定対象。
    auto time = [&](std::size_t h) { return minutes[h]; };  // 二つ目の推定対象。
    // どちらの評価も同じ分布・同じ回答モデルを使用。
    ActiveQuerySelector s(4, 2, model);

    int best_q = questions.front();
    double best_score = -1;
    for (int q : questions) {
        const std::array one{q};  // 候補を一つにすると、この質問だけの利得が取れる。
        // 個数の期待二乗誤差の減少。
        const auto a = s.select_for_squared_error(one, count);
        // 時間の期待二乗誤差の減少。
        const auto b = s.select_for_squared_error(one, time);
        // 共通の損失単位に換算。
        const double score = count_weight * a.best->gain + time_weight * b.best->gain;
        if (score > best_score) {
            best_q = q;
            best_score = score;
        }
    }
    std::cout << "question=" << best_q << " combined_gain=" << best_score << '\n';
}
```

**出力例**

```text
question=1 combined_gain=5
```

個数だけを聞くと分散が4減り、時間だけを聞くと分散が100減る。入力の係数なら合計損失の改善は4対5。個別目的の最良候補だけを比較すると、一般にはバランスのよい第三の質問を見逃し得るので、各質問の利得どうしを足す。

### 21 前の回答で、次に実施できる検査が変わる

箱の中身は、紙2種類または布2種類。最初に材質を確かめたら、紙なら繊維試験、布なら織り方試験を使える。未判定の材質に専用試験をかけられないので、回答を受けた後にその場で合法な質問列を作る。

**入力形式**　最初に返った材質（紙0・布1）と、その材質の専用試験の実回答（0または1）。

**入力例**

```text
1 0
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <algorithm>
#include <array>
#include <cstddef>
#include <iostream>
#include <iterator>
#include <string>

// 最初に返った材質（紙0・布1）と、その材質の専用試験の実回答（0または1）。
int main() {
    std::size_t material, reading;
    if (!(std::cin >> material >> reading) || material > 1 || reading > 1) return 1;
    const std::array<std::string, 2> names{"paper_fiber", "cloth_weave"};
    auto model = [](std::size_t h, int q) {  // h=0,1は紙、2,3は布。各材質内に2種類ある。
        if (q == 0) return h >= 2;
        if (q == 1) return h == 1;
        return h == 3;
    };
    auto label = [](std::size_t h) { return h; };  // 最終的に4種類のどれかを当てる。
    ActiveQuerySelector s(4, 2, model);  // 確定回答の二択モデル。
    if (!s.observe(0, material)) return 1;  // 質問0は既に行った材質判定。

    const int specialist = material == 0 ? 1 : 2;
    // 材質の再確認と、解禁された専用試験だけが合法。
    const std::array legal{0, specialist};
    // この時点の合法な候補だけを比較。
    const auto r = s.select_for_accuracy(legal, label);
    const int q = legal[r.best->index];  // 質問値1または2が対応する専用試験。
    if (!s.observe(q, reading)) return 1;  // 今選んだ試験の実回答を反映する。
    const auto w = s.weights();  // 確定した種類を仮説番号で取り出す。
    const auto id = std::distance(w.begin(), std::max_element(w.begin(), w.end()));
    std::cout << "test=" << (q == 0 ? "material" : names[material]) << " class=" << id << '\n';
}
```

**出力例**

```text
test=cloth_weave class=2
```

最初の回答が布なら、紙の試験は一度も候補に入らない。この運用は1問ごとの再選択。回答によって合法手が変わる全期間の最適計画を `select_for_accuracy_plan` にそのまま渡すことはできない。

### 22 二つの検査を、結果を見る前にまとめて発注する

生産開始前に検査を2件まとめて発注する。最初の結果を見てから2件目を変えることはできない。そこで「同時発注する2件の組」を一つの質問とし、4通りの回答パターンを返す問題にする。

**入力形式**　規格段階0～3の事前重み4個（正）。個別検査1・2・3は「規格段階がその番号以上か」を正しく返す。選ぶ検査の組に順序はない。

**入力例**

```text
1 2 3 4
```

**コード**

```cpp
#include "active_query_selector_v11.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>

// 規格段階0～3の事前重み4個（正）。
// 個別検査1・2・3は「規格段階がその番号以上か」を正しく返す。
// 選ぶ検査の組に順序はない。
int main() {
    std::array<double, 4> prior{};
    for (auto& w : prior) {
        if (!(std::cin >> w) || w <= 0) return 1;
    }
    using Panel = std::array<int, 2>;
    const std::array panels{Panel{1, 2}, Panel{1, 3}, Panel{2, 3}};

    // 2件の発注を一つの質問として評価する。
    auto model = [](std::size_t h, const Panel& p) {
        const int stage = static_cast<int>(h);
        // 回答00～11を0～3に符号化。
        return 2 * static_cast<int>(stage >= p[0]) + static_cast<int>(stage >= p[1]);
    };
    auto label = [](std::size_t h) { return h; };  // 最後は規格段階を一つだけ提出する。
    // 組としての回答は最大4種類。起きないパターンがあってよい。
    ActiveQuerySelector s(prior, 4, model);
    // 全3組で最終正答率の増分を比較する。
    const auto r = s.select_for_accuracy(panels, label);
    const auto& panel = panels[r.best->index];  // 戻り値は検査の組の位置。
    // 2件合わせた改善。
    std::cout << "order=" << panel[0] << '+' << panel[1] << " gain=" << r.best->gain << '\n';
}
```

**出力例**

```text
order=2+3 gain=0.5
```

境界2・3の組なら、区別できずに残るのは段階0と1だけ。その組では重み2の段階1を答え、他の2段階は特定できるため、平均正答率は9/10。質問前の4/10から0.5改善する。確率的な検査にもこの表現を使えるが、その場合は2件の**同時確率**を用意する（例11）。
