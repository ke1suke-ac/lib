# 能動的クエリ選択（ActiveQuerySelector）サンプルコード集

[APIリファレンス](#2-apiリファレンス) と [用途から探せる35例](#3-ユースケース) を収録した。全例に標準入力、コンパイルできる C++20 のコード、標準出力を掲載した。初めて使う場合は [ステップバイステップガイド](./active_query_selector_step_by_step_v18.md) も参照。質問を複数回行ってから行動を選ぶ一連の処理は [例26](#26-有料の質問を二回して扉を選ぶ)、追加の質問をせずに判断する処理は [例29](#29-追加質問ができないときの四つの答え方)で試せる。先読みをどこまで深くするかは [2.6節](#26-先読みの手数の目安) と [例32](#32-先読みの手数と実行時間を測る) を参照。候補も質問回数も多い場合は [2.7節](#27-残り回数が多いときの選び方) と[8問後の比較表](#8問を終えたときの損失と時間)から読める。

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

$\sum$ は該当する全項を足す記号、 $\max$ は候補のうち最大の値を取る記号である。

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

### 1.3 複数問なら、途中の回答に合わせて選ぶ

例えば、荷物が「重い」なら重量を、「軽い」なら大きさを次に調べたい。このように、**それまでの回答ごとに次の質問を決める規則**を $\pi$ と書く。最初の質問もこの規則に含める。 $D$ は今回の評価に含める質問数、 $r$ はその間に返る回答の列、 $P_ {\pi}(r)$ はその列が生じる確率である。最後の分布を $w_ {r}$、その経路で実際に聞く $D$ 問の費用の合計を $C_ {\pi}(r)$ とする。

$$G_ {D}(\pi)=R(w)-\sum_ {r:P_ {\pi}(r)>0}P_ {\pi}(r)\cdot R(w_ {r})$$

$$S_ {D}(\pi)=G_ {D}(\pi)-\sum_ {r:P_ {\pi}(r)>0}P_ {\pi}(r)\cdot C_ {\pi}(r)$$

目標は $S_ {D}(\pi)$ が最大になる規則を選ぶこと。つまり、**評価対象の質問を終えた時点の改善量**から、実際にかかる費用の平均を引いて比べる。費用がなければ改善量だけでよい。例えば2問目の費用が半々の確率で1か2、1問目が無料なら、計画の費用は平均1.5である。返ってくるのは規則の最初の質問と、計画全体の評価値である。

## 2. APIリファレンス

対象は C++20 の [active_query_selector_v18.hpp](./active_query_selector_v18.hpp)。本体はグローバル名前空間の `ActiveQuerySelector<Model>`。区間変換関数 `integer_bands` は `active_query` 名前空間にある。以下では `s` を作成済みのセレクター、`S` をその型（`decltype(s)`）とする。表の呼び出しは引数順を示す。**省略可と明記した引数以外はすべて必須で、デフォルト値はない。公開の列挙型はない。** 回答番号・ラベル番号の意味は使い手が決める。

計算は `double` で行う。値・損失・費用・累積対数尤度は、途中の差・積・二乗・総和も有限になる単位で渡す。例えば損失の単位を円から万円に変えるなら、質問費用も同じ単位にそろえる。極小の経路確率は0に丸まることがあり、ほぼ同点の候補の順位や、桁が大きく違う対数尤度の合計は丸めの影響を受ける。引数の範囲は利用者が守る前提で、不正な引数の検出を目的にしたAPIではない。

### 2.1 コンストラクタ、モデル、仮説の状態

| 呼び出し | パラメータと有効範囲 | 戻り値・効果 |
|---|---|---|
| `ActiveQuerySelector(n, k, model)` | `n` は正の仮説数、`k` は正の回答数（ともに `std::size_t`）。`model` は下表の予測関数 | セレクターを構築。仮説番号0～`n-1` に等確率を置く |
| `ActiveQuerySelector(weights, k, model)` | `weights` は個数を取得できる非空の列（`std::ranges::sized_range`）。各要素は `double` に変換できる有限の非負値、少なくとも一つは正。`k` と `model` は同上 | セレクターを構築。重みの合計を1に正規化して所有する。仮説数は列の長さ |
| `s.weights()` | 引数なし | `std::span<const double>`。仮説番号順の読み取り専用ビュー。更新・`reset` 前の状態を残すには値をコピーする |
| `s.reset(weights)` | コンストラクタと同じ条件の新しい重み列。長さの変更も可能 | `void`。得ていた証拠を捨てて分布を再初期化。モデルと回答数は同じ。表を使うモデルなら新しい全仮説番号が表の範囲内であること |

`model(h, q)` は「仮説番号 `h` が真のとき、質問の**値** `q` に何が返るか」を表す。モデルは値としてセレクターに格納される。参照キャプチャした表はセレクターの使用中も生存させる。選択では `const` で呼び出せるモデルを使い、同じ仮説・質問への予測が呼び出し順に依存しないようにする。乱数を引いて実測を模擬するのは、選んだ質問を利用側で実行する段階である。

| `model(h,q)` の戻り値 | 範囲と解釈 | 例 |
|---|---|---|
| 整数型（`bool` を含む） | 0以上 `k` 未満の**確定回答番号**。`false` は0、`true` は1 | 文字番号25が必ず返るなら整数 `25` |
| 浮動小数点型 | `k==2` 専用。値 `p` は0以上1以下で、**回答1が出る確率**。回答0の確率は `1-p` | `0.8` は80%の確率で回答1。`k>2` で `1.0` を回答番号1の意味には使えない |
| `pred[y]` で読める確率列 | 回答番号順に `k` 要素、各値は0以上1以下で合計1。大きさを持つ型は長さ `k`。参照やポインタで返す場合も読み取り中に全要素が有効なこと | `std::array<double,3>{0.1,0.3,0.6}`。整数の入った列でも要素は回答確率として解釈される |

### 2.2 質問を選ぶメソッド

すべての選択メソッドは、今の重みを使って**これから聞く1問の位置**を返す。実回答による重みの更新は行わない。例えば `r.best->index==1` なら、実行する質問の値は `queries[1]` である。`best` が空でないことを確かめてから取り出す。

- `queries` は `std::ranges::size(queries)` と `queries[i]` が使える列。質問の型は任意で、構造体も使える。空なら `best` は空、`timed_out` は偽。同じスコアの評価済み候補では元の列で先にある位置を優先する。
- 最後の `opt` は**すべての行で省略可**。既定値は制限時間なしの `S::Options`（2.5節）。
- 表中では `qs` を `queries` の略記とする。1問版の戻り値は `S::Result`、複数問版は `S::PlanResult`。最下行だけはそれぞれ `S::ScreenedResult`、`S::ScreenedPlanResult` を返す。

| 目的 | 今回の1問だけを評価 | 今回を含めて `turns` 問を評価 |
|---|---|---|
| 仮説の情報利得 | `s.select(qs, opt)` | `s.select_plan(qs, turns, opt)` |
| ラベルの情報利得 | `s.select_for_target(qs, label, opt)` | `s.select_for_target_plan(qs, label, turns, opt)` |
| 最後に一つ答えるラベルの正答率 | `s.select_for_accuracy(qs, label, opt)` | `s.select_for_accuracy_plan(qs, label, turns, opt)` |
| 実数の平均二乗誤差を減らす | `s.select_for_squared_error(qs, value, opt)` | `s.select_for_squared_error_plan(qs, value, turns, opt)` |
| 最終行動の期待損失を減らす。質問費用は0 | `s.select_for_decision(qs, actions, loss, opt)` | `s.select_for_decision_plan(qs, actions, loss, turns, opt)` |
| 質問費用も含めて損失を減らす | `s.select_for_decision(qs, actions, loss, cost, opt)` | `s.select_for_decision_plan(qs, actions, loss, turns, cost, opt)` |
| 候補を絞って仮説の情報利得を比較 | `s.select_screened(qs, samples, finalists, rng, opt)` | `s.select_screened_plan(qs, samples, finalists, turns, rng, opt)` |

| 引数 | 渡すものと範囲 |
|---|---|
| `label(h)` | 仮説番号から整数型のラベル値を返す。負値、飛び番号、同じラベルの重複可。仮説ごとに別ラベルなら `h` 自身を返せばよい |
| `value(h)` | 仮説番号から予測したい有限な実数を返す。`double` に変換可能で正負とも可。二乗誤差の目的では実数を自由に提出できる前提 |
| `actions` | 個数と位置アクセスが使える行動の列。質問が非空のときは1行動以上。`decide` に渡すときは常に非空 |
| `loss(a,h)` | 行動の**値** `a` と真の仮説番号 `h` から有限な損失を返す。小さいほどよい。負値も可。利益を最大化するなら利益の符号を反転する（例27） |
| `cost(q)` | 質問の**値** `q` から `loss` と同じ単位の有限な費用を返す。負値は補助に相当する。費用なしの呼び出しでは全て0 |
| `turns` | 正の `std::size_t`。今回の1問を含む先読みの深さ。実際の残り回数より短くてもよい。候補位置の個数を超える指定はその個数までに切り詰める。深さの見積もりは [2.6節](#26-先読みの手数の目安) を参照。1なら対応する1問版と同じ目的。残り0問のときは選択を呼ばず、下表の判断用メソッドを使う |
| `samples` | 正の `std::size_t`。候補を絞るための標本予算。同じ段階の質問間で標本を共有する。段階ごとの標本数が異なる場合がある |
| `finalists` | 正の `std::size_t`。精査に残す候補数。複数問版では少なくとも指定手数分の位置を残す |
| `rng` | `std::uniform_random_bit_generator` を満たす変更可能な乱数器の参照。例えば `std::mt19937`。標本を抽出すると状態が進む。再現には同じ環境で候補順と初期状態をそろえ、期限を設けない |

**先読みの前提と操作。** 同じ仮説のもとで、各回の観測誤差は独立とする。どの回答でも残った質問位置が合法であること。同じ経路では同じ位置を再使用しない。独立に同じ検査を繰り返せるなら、同じ値を別々の位置に用意する（例08）。故障が続くなら仮説に含める（例17）。回答で使える検査が変わる場合は例21、事前にまとめて決める場合は例22を参照。

1. 今回を含む残り回数の範囲で先読みの深さを決め、返された質問を一つだけ実行する。
2. `s.observe(q, y)` で実回答を反映し、使用済みの**位置**を候補列から消す。`s` は内部で使用履歴を管理しない。
3. 手数を1減らす。まだ聞けるなら更新後の重みで選び直す。終わったら現在の重みで最終判断する。

**手数と費用。** 指定した手数を使い切る条件で、最終時点の改善量を評価する。費用があれば、途中の回答で変わる後続質問の費用も含めた平均を引く。`score` が負でも候補は返る。聞かない自由があるなら、1問の場合は例06、複数回の場合は例30を参照。先読み結果を各回で合計すると、残りの質問を重複して数えてしまう。

**絞り込みの有無。** 以下では、現在の `weights()` のうち正のものの数を有効仮説数と呼ぶ。

| 条件 | 実際の比較 |
|---|---|
| `select_screened` または `select_screened_plan` の手数1 | `samples` が有効仮説数以上、`finalists` が候補数以上、`k==1` のいずれかなら通常の `select` に切り替わり、`screened=0` になる |
| `select_screened_plan` で手数2以上 | `k==1`、有効仮説が1個、`max(finalists, turns)` が候補数以上のいずれかなら `select_plan` に切り替わり、`screened=0` になる |
| それ以外の複数問の絞り込み | 1問の情報利得で候補を絞り、その中だけで後続質問も探す。`samples` が有効仮説数以上なら最初の順位付けも全有効仮説で行うが、候補は絞る（例28） |

### 2.3 予測と最終判断

次のメソッドはすべて現在の分布を読むだけで、質問の実行も観測の更新も行わない。質問前、途中、最後のいずれでも呼べる。引数に既定値はない。

| 呼び出し | 引数 | 戻り値・同点の扱い |
|---|---|---|
| `s.answer_probabilities(q)` | モデルに渡せる質問値1個 | `std::vector<double>`。長さ `k`。要素 `y` は全仮説で平均した回答 `y` の確率。各値は0〜1、合計は丸め誤差を除き1 |
| `s.most_likely_hypothesis()` | なし | `std::size_t`。最大重みの仮説番号。0〜仮説数−1。同点なら最初の番号 |
| `s.most_likely_label(label)` | 2.2節と同じ `label(h)` | ラベル値の整数型（参照や `const` を除いた型）。同じラベルの確率を足して最大の**ラベル値**を返す。同点なら小さい値 |
| `s.mean(value)` | 2.2節と同じ `value(h)` | `double`。値の重み付き平均。候補にない小数も返り得る |
| `s.decide(actions, loss)` | 非空の行動列と2.2節の `loss(a,h)` | `S::Decision`。期待損失が最小の行動の位置と、その期待損失。同点なら先頭の行動。質問料金は含まない |

`model(h,q)` は特定の仮説での予測、`answer_probabilities(q)` は仮説を確定させずに見た回答の確率、`weights()` は仮説自体の確率である。例02では重いとの報告が来る確率と、報告を受けて本当に重い確率を区別する。

### 2.4 実観測を反映するメソッドと補助関数

| 呼び出し | 各引数の意味・範囲 | 戻り値と効果 |
|---|---|---|
| `s.observe(q, y)` | `q` は実際に聞いた質問の**値**。`y` は0以上 `k` 未満の回答番号（`std::size_t`）。`q` を直前に `select` した必要はない | `bool`。予測に従って分布を更新できれば `true`。現在あり得る全仮説で不可能な観測なら `false` で分布を保つ |
| `s.observe_log_likelihood(log_like)` | `log_like(h)` は「今回の実測」の仮説別**自然対数尤度**。有限値または負の無限大。尤度0は負の無限大、全仮説に共通な加算定数は任意。連続値では確率密度の対数も可 | `bool`。成功時は `true`（重みが同じ比率のままでも成功）。全仮説で不可能なら `false` で分布を保つ |
| `active_query::integer_bands(edges, log_mass)` | `edges` は厳密昇順の `std::array<int,E>` で `E≥2`。`log_mass(lo,hi)` は両端を含む整数区間 `[lo,hi]` の確率の自然対数。正の確率なら0以下の有限値、確率0なら負の無限大 | `std::array<double,E-1>`。要素 `i` は `[edges[i],edges[i+1])` の通常確率。正規化や両端の外側の付け足しは行わない |

`observe` は、モデルに `const` と非`const` の両方の呼び出しがあれば選択と同じ `const` 版を使う。観測更新だけなら非`const` のみのモデルも使える。同一測定を `observe` と `observe_log_likelihood` の両方で処理すると、同じ証拠を2回数えることになる。確率列の総和や添字などは呼び出し側が満たす入力条件であり、`false` は不正な引数全般を検出する戻り値ではない。

### 2.5 時間制限、戻り値、デバッグ出力

`S::Options` は次の2フィールドを持つ。各選択呼び出しに渡す。両方を指定すると早い方の期限が効く。時間の確認は協調的で、ユーザーの関数や標準ライブラリの並べ替えを実行している間は中断できない。

| フィールド・型 | 値の意味 | デフォルト |
|---|---|---|
| `time_limit_us`（`std::optional<std::int64_t>`） | 呼び出し当たりのマイクロ秒。指定値は0以上。0は即時期限。`INT64_MAX` は相対制限を設けない扱い | `std::nullopt` |
| `deadline`（`std::chrono::steady_clock::time_point`） | 共有できる絶対期限。過去なら既に期限到達。相対予算との併用可 | 同じ型の `time_point::max()` |

`S::Choice` は質問候補一つ、`S::Decision` は最終行動の判断、`S::Result` は選択1回分。`S::PlanResult` は `Result` を継承し、`turns` を加える。`S::Screened<Base>` は指定した結果型 `Base` を継承し、`screened` と `approximate()` を加える。`S::ScreenedResult` は `Screened<Result>`、`S::ScreenedPlanResult` は `Screened<PlanResult>` の別名である。

| フィールド | 値の意味・範囲 | 初期状態 |
|---|---|---|
| `Choice::index`（`std::size_t`） | 選ばれた質問位置。返却時は0以上、候補数未満 | メンバー初期値の指定なし |
| `Choice::gain`（`double`） | 費用控除前の非負の改善量。情報はビット、正答率は確率差、二乗誤差と損失は各目的の単位 | メンバー初期値の指定なし |
| `Choice::score`（`double`） | 順位付けに使う値。意思決定では `gain` から評価した全質問の期待費用を引くので負もあり得る。その他は `gain` と同じ | メンバー初期値の指定なし |
| `Decision::index`（`std::size_t`） | 0以上、行動数未満の行動の位置。行動値は `actions[d.index]` | メンバー初期値の指定なし |
| `Decision::expected_loss`（`double`） | 選んだ行動の期待損失。負値もあり得る。実行済みの質問費用は含まない | メンバー初期値の指定なし |
| `Result::best`（`std::optional<Choice>`） | 返せる候補があればその情報、なければ空。時間切れでも候補を含む場合がある | 空 |
| `Result::evaluated`（`std::size_t`） | 評価完了扱いの候補数。0～候補数。先読みでは返却時の深さ、粗評価付きでは精査の件数。自明な同点を一括評価することもあり、モデル呼び出し回数とは異なる | 0 |
| `Result::timed_out`（`bool`） | 期限到達で評価を打ち切ったとき `true`。空候補列は `false` のまま `best` が空 | `false` |
| `PlanResult::turns`（`std::size_t`） | 返した値を評価した手数。`best` が空なら0。期限ありでは、候補を1件以上完了した最深段階。全候補がその深さで完了したとは限らない | 0 |
| `Screened<Base>::screened`（`std::size_t`） | 初回の粗評価が完了した質問数。0～候補数。精査件数は `evaluated` を見る | 0 |

| メソッド・演算子 | 引数 | 戻り値・使い方 |
|---|---|---|
| `r.index_or(fallback)` | `fallback` は任意の `std::size_t`。既定値なし | `std::size_t`。`best` があればその `index`、なければ指定値。候補が空ならどの位置も参照できない |
| `r.approximate()`（両方の `Screened` 型） | なし | `bool`。`best` があり、かつ `evaluated==0` のときだけ真。偽でも粗評価で捨てた候補を含めた最適性までは保証しない |
| `operator<<(os, x)` | `os` は `std::ostream&`、`x` は `Choice`、`Decision`、`Result`、`PlanResult`、`ScreenedResult`、`ScreenedPlanResult` のいずれかの定数参照 | 同じ `std::ostream&` を返す。`std::cout << r`、`std::cerr << d`、`best` があれば `std::cerr << *r.best` と書ける |

ストリーム出力は結果を1行にまとめる。空候補は `best=none`。改行や小数の表示精度は利用側で指定する。`weights()` や `answer_probabilities` で得た列を表示する場合は、必要な要素をループで出力する。

**時間切れの読み方**

- まず `best` を確認する。`timed_out=true` でも完了した候補を返せる場合がある。`index_or(0)` の0は利用者が指定した代替位置であり、候補列が空のときは使えない。
- 次に `turns` と `evaluated` を確認する。期限があると、浅い計画で得た候補を保持しながら深い計画を調べる。指定した手数に届いていても、その深さで全候補を調べ終えたとは限らない。
- `select_screened_plan` では精査が間に合わないと1問の比較結果まで戻ることがある。その場合、`best` があれば `turns=1`。初めから全有効仮説で1問の比較をしたなら `evaluated=screened`、標本による概算しかなければ `evaluated=0` である。`approximate()` は返した値が標本だけに基づくかを示す。候補を絞った影響や手数の不足は別に確認する。

### 2.6 先読みの手数の目安

`turns` は今回の質問を含めて1以上。実際の深さは質問候補数までで、固定の「推奨最大ターン数」はない。**2問を測ってから、もう1問増やすか決める**と判断しやすい。[例32](#32-先読みの手数と実行時間を測る) には手元で計測できるコードがある。

質問候補が $Q$ 個、回答が $K$ 種類で、すでに $d$ 問分の並びを数えたとする。同じ位置は二度使えないので、次に選べる質問は $Q-d$ 個。質問と回答の組をすべて並べたときの経路数を $L_ {d}$ とすると、1問増やしたときの本数は次のようになる。

$$L_ {0}=1,\qquad L_ {d+1}=L_ {d}\cdot(Q-d)\cdot K$$

- **概算。** 候補10個、回答2種類なら、1問で20通り、2問で $20\cdot 9\cdot 2=360$ 通り、3問で $360\cdot 8\cdot 2=5760$ 通り。2問で1 msなら3問で約16 msを見込んで試す。1問版は処理が異なるので、時間の換算は2問以上を起点にする。
- **目的による違い。** どの回答でも全仮説が残るなら、末端の経路数に重みが正の仮説数を掛けると作業量の目安になる。`select_for_decision_plan` はさらに行動数を掛けて見積もる。これは比較のための量で、実行命令数ではない。
- **例外。** 確率0の枝の除外や正答率の上限による打ち切りで軽くなることがある。全候補を使い切る深さでは質問順の比較を省く。`select_screened_plan` では2問以上を先読みするとき、絞り込み後の候補数を使い、最初の順位付けの時間も見込む。残す数が変わる場合は経路数を数え直す。
- **本番。** 残り5回でも、時間内に3問先までしか読めなければ3、3、3、2、1問と指定できる。実回答を1回ずつ反映し、使った質問位置を消して再計画する。先読みの範囲を超える分の利得や費用は、その回の評価に含まれない。

[ガイドの付録F](./active_query_selector_step_by_step_v18.md#先読みの実測例) では6系統のメソッドを同じ入力で比較している。

### 2.7 残り回数が多いときの選び方

残りが20回でも、次に選ぶのは1問でよい。まず全候補で1問版を繰り返し、比較の基準にする。次に少数の質問で最大2問先を読み、最後の成績に差が出るか確かめる。時間が足りないときは、次の順で検討する。

| 状況 | 試す方法 | 確認すること |
|---|---|---|
| 仮説全体の情報を集めたい。1問の全候補評価も重い | [例33](#33-多数の質問を残り時間に合わせて絞る) の `select_screened_plan`。深さ1なら `select_screened` も使える | 標本予算 `samples`、残す質問数 `finalists`、深さ `turns` を別々に変える |
| 最後に行動を選ぶ。似た質問が多い | [例34](#34-水位の分布に沿って候補を残し設定値を決める) のように、1問版の最良候補と、違う回答が出そうな質問を残す | `select_for_decision_plan` に渡した列の中の位置を、実際の質問に戻す |
| 質問に自然な順序がない。似た機器が多数ある | [例35](#35-種類ごとに代表を残してランプを読む) のように、種類ごとに代表を選ぶ | 1種類から何問必要か。1問ずつでは無価値でも組み合わせて役に立つなら、対になる質問を両方残す |
| 1問の正答率や損失差が同点ばかり | [ガイドの64個の引き出し](./active_query_selector_step_by_step_v18.md#1問先の正答率が同点になる例) のように、序盤は情報量も試し、終盤は最終目的で残りを読む | 提出に関係のない情報を集めていないか。ラベルが目的なら `select_for_target` も候補になる |

自分で候補を減らす方法は `select_for_target_plan` や `select_for_squared_error_plan` にも使える。`select_screened_plan` が返すのは仮説全体の情報量で選んだ先頭の質問であり、他の目的にそのまま渡せる上位候補の一覧は返さない。

**最後まで比べる。** 各回の先読みの得点を足すと、同じ将来の質問を繰り返し数える。実際の最終成績と合計時間を記録する。水位を8回測る例では、[候補数と深さを変えた比較](#8問を終えたときの損失と時間)を掲載した。

## 3. ユースケース

各例は独立したプログラムである。使いたい例のコード全体を `example.cpp` に、同じ例の入力例を `input.txt` に保存する。同じフォルダに `active_query_selector_v18.hpp` を置く。例31だけは `particle_filter_v12.hpp` も置く。次のコマンドで実行できる。

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -Wconversion -Wno-expansion-to-defined example.cpp -o example
./example < input.txt
```

一式を展開した場合は、`examples/s26.cpp` が例26、`s26.in` がその入力、`s26.out` が出力例である。各番号を読み替えて使える。ヘッダのあるフォルダから次のように実行する。

```sh
g++ -std=c++20 -O2 -I. examples/s26.cpp -o example
./example < examples/s26.in
```

標準入力の数値は各例に記した範囲で、期待値などが浮動小数点数で表現できる値を使う。例中で「実回答」として標準入力から読む値は、実機なら質問を選んで送った後に届く値に置き換える。各例の出力は入力例を実行した結果である。末尾の丸めや乱数を使う結果は環境により変わり得る。候補が非空で期限もない例では、`best` に値が入る前提で直接参照する。期限を設ける場合は例14を参照。

| 用途 | 該当するサンプル |
|---|---|
| モデルから質問を選ぶ | [01 単語の文字位置](#01-辞書の単語を知るには何文字目を聞くか) ／ [02 誤検知するセンサー](#02-誤検知のあるセンサーを選び実測値で確率を更新する) ／ [09 時刻の帯](#09-到着時刻の予測から早い定刻遅いの回答を作る) ／ [12 「不明」も観測](#12-読み取り失敗も一つの観測として印字方式を見分ける) ／ [19 地図の長方形](#19-地図上で調べる長方形を一つ選ぶ) |
| 最終目的を変える | [03 産地の情報量と正答率](#03-陶器の産地を知りたいときと一つだけ言い当てたいとき) ／ [04 来客数の誤差](#04-来客数を予測するためどの指標を確認するか) ／ [05 配車の損失](#05-積み残しと空きスペースの損失から配車前の確認を選ぶ) ／ [06 有料検査と見送り](#06-有料検査を依頼するかそのまま仕分けるか) ／ [20 二つの数値目標](#20-個数と作業時間の二つの予測を同時に改善する) |
| 複数回・複数件の検査を設計する | [07 版の特定](#07-表示が初めて変わった版を残り手数から逆算して探す) ／ [08 独立な再撮影](#08-同じ場所を何回撮れば色を当てやすくなるか) ／ [11 相関するランプ](#11-単独では情報のない二つのランプを一緒に読む) ／ [17 配線の校正](#17-測定器の恒常的な反転を対象の状態と同時に推定する) ／ [21 回答で解禁される検査](#21-前の回答で次に実施できる検査が変わる) ／ [22 事前に発注する検査の組](#22-二つの検査を結果を見る前にまとめて発注する) |
| 実データを分布に取り込む | [10 連続値の温度](#10-温度計の連続値からどの箱に近いかを推定する) ／ [15 ロットの切り替え](#15-ロットが替わるたびに過去の観測を引き継がず検査をやり直す) ／ [16 矛盾記録の検出](#16-矛盾したスキャンが混じる記録から失敗した更新だけを検出する) ／ [18 要約で選び生値で更新](#18-測定前は粗い区分で採点し実測後は元の整数値を生かす) |
| 計算予算に収める | [13 多数候補の絞り込み](#13-大量のアンケート項目を標本で絞ってから精査する) ／ [14 画面の応答期限](#14-画面の応答期限を守り評価が間に合わなければ既定質問を使う) ／ [32 先読みの手数と実測](#32-先読みの手数と実行時間を測る) |
| 候補も質問回数も多い | [33 時間の配分](#33-多数の質問を残り時間に合わせて絞る) ／ [34 分布に沿った絞り込みと意思決定](#34-水位の分布に沿って候補を残し設定値を決める) ／ [35 種類別の代表](#35-種類ごとに代表を残してランプを読む) |
| 複数問で情報や精度を得る | [23 水位](#23-二つの境界を順に測って水位を絞る) ／ [24 スイッチの不一致](#24-単独では情報がないスイッチの不一致を調べる) ／ [25 待ち時間](#25-二つの確認で待ち時間を予測する) ／ [28 絞り込みと先読み](#28-温度の境界を絞ってから先読みする) |
| 何を提出するか決める | [26 有料質問と扉](#26-有料の質問を二回して扉を選ぶ) ／ [27 仕入れ利益](#27-需要を聞いて仕入れの利益を最大にする) ／ [29 質問なしの判断](#29-追加質問ができないときの四つの答え方) ／ [30 検査の見送り](#30-追加検査を省ける条件を表す) |
| 粒子フィルタと併用する | [31 移動する台車の区画を当てる](#31-particlefilter-と併用して移動する台車の区画を当てる) |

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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
    const auto predicted = s.answer_probabilities(pos);  // 添字0～25はA～Zの順。
    std::cout << "P(T)=" << predicted['T' - 'A'] << '\n';  // 実際に聞く前の予測。
    std::cout << r << '\n';  // Resultを直接出力。gainの単位はビット。
}
```

**出力例**

```text
column=3
P(T)=0.4
best={index=2, gain=1.92193, score=1.92193}, evaluated=3, timed_out=false
```

末尾は T、R、N、G の4種類に分かれる。`answer_probabilities` の T に対応する要素は、CAT と DOT の2語分で0.4。先頭と中央はそれぞれ2種類しかなく、この辞書では末尾を聞くのが最も有利になる。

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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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

    const auto p = s.answer_probabilities(sensor);  // 今の分布でのセンサーの返答を予測する。
    std::cout << "p_report_heavy=" << p[1] << '\n';  // 「重い」と報告される確率。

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
p_report_heavy=0.7
p_heavy=0.964286
```

Bが1を返す確率は、質問前なら $(1\cdot 0.1+3\cdot 0.9)/4=0.7$。実際にBで1が出たとき、軽い場合の重みは $1\times 0.1$、重い場合は $3\times 0.9$ に比例する。後者の確率は $2.7/2.8$ になる。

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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
    const int guess = s.most_likely_label(label);  // 未測定時の最有力産地。同率なら小さいID。
    std::cout << "prior_origin=" << guess << '\n';
}
```

**出力例**

```text
info_cut=3 bits=0.721928
hit_cut=2 gain=0.3
prior_origin=10
```

質問前は産地10と20が重み4で並ぶ。`most_likely_label` は小さい値の10を返す。境界3を聞くと産地30かどうかが確定する。一方、境界2なら「いいえ」で産地20、「はい」で産地10を答えると重み7/10が当たる。質問前の正答率4/10からの増分は0.3、すなわち30パーセントポイントである。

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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>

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

    const double estimate = s.mean(value);  // 選択時と同じ人数表を使い、観測後の平均を取る。
    std::cout << "cut=" << q << " expected_visitors=" << estimate << '\n';
}
```

**出力例**

```text
cut=3 expected_visitors=42
```

80人のケースだけを分ける境界3を選ぶ。実回答が0なら、`mean` が返すのは残る3ケースの平均42人。質問の `gain` の単位は人²だが、最後の予測値の単位は人である。

### 05 積み残しと空きスペースの損失から、配車前の確認を選ぶ

荷物が3、6、9、12個のいずれかで、小・中・大のどの車を送るかを決める。車の空きと積み残しの損失が異なる。荷物の個数を正確に当てる必要はなく、選ぶ車が適切ならよい。

**入力形式**　空き1個当たりの損失、積み残し1個当たりの損失（いずれも有限・非負）、選んだ確認への実回答0または1。質問値は荷物数の下限。候補シナリオは等確率。

**入力例**

```text
1 5 1
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>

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

    const auto d = s.decide(capacities, loss);  // 観測後に同じ損失関数で配車を決める。
    const int chosen = capacities[d.index];     // d.index は車の列の位置。積載数はこの値。
    std::cout << "ask_at_least=" << q << " send_capacity=" << chosen << '\n';
    std::cout << d << '\n';  // 車の位置と、選んだ車での残りの期待損失。
}
```

**出力例**

```text
ask_at_least=6 send_capacity=12
{index=2, expected_loss=3}
```

入力例では「6個以上か」を聞く。はいなら6・9・12個が等確率で残り、積み残しの損失が重いため12個積める車を選ぶ。`decide` の `index=2` は車の候補の位置。空きは6・3・0個なので、1個当たりの損失1を掛けた期待損失は3である。

### 06 有料検査を依頼するか、そのまま仕分けるか

封筒に壊れ物が入っているかを確かめたい。精密検査と簡易検査で誤判定率も料金も違う。壊れ物を普通扱いする損失が大きいので、最も精密な検査が常に得とは限らない。

**入力形式**　精密検査・簡易検査の料金（この順に有限・非負）。壊れ物と普通品は等確率。検査なしを基準スコア0とする。

**入力例**

```text
0.8 0.05
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
        const auto d = s.decide(padded, loss);  // 検査を省くなら、現在の重みで最終判断する。
        std::cout << "skip pad=" << padded[d.index] << '\n';  // 1なら強化、0なら普通梱包。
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

無検査の最小期待損失は1。簡易検査なら誤判定による期待損失が0.4になり、料金を引いた改善は0.55。両方の料金を2に変えると出力は `skip pad=1` になる。これは `decide` が検査なしで強化梱包を選ぶ場合である。

### 07 表示が初めて変わった版を、残り手数から逆算して探す

アプリの版1～4のどこかで文字の表示が変わり、それ以降はずっと新表示だとする。好きな版を一つ起動して旧表示か新表示かを確認できる。起動回数が限られるとき、最後に変更版を当てる確率を最大にする。

**入力形式**　起動できる回数 `D`（1～3）と実演用の真の変更版（1～4）。実演用の値は、ライブラリが質問を選んだ後の回答にだけ使う。

**入力例**

```text
2 3
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
#include <cstddef>
#include <iostream>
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
    const auto version = s.most_likely_label(label);  // 確率最大の版番号を取得。同率は小さい版。
    std::cout << "guess=" << version << '\n';
}
```

**出力例**

```text
version=2 best={index=1, gain=0.75, score=0.75}, evaluated=3, timed_out=false, turns=2
version=3 best={index=1, gain=0.5, score=0.5}, evaluated=2, timed_out=false, turns=1
guess=3
```

最初に版2を調べると2候補ずつに分かれる。旧表示なら次は版3、新表示なら版1を起動して特定できる。最初の `gain` は2回を使い終えた時点の改善である。`most_likely_label` の戻り値は版番号なので、仮説番号のように1を足す必要はない。

### 08 同じ場所を何回撮れば、色を当てやすくなるか

台紙は白か黒。1枚ごとのカメラ判定は80%正しく、台紙の色が決まれば撮影ごとの誤りは独立とする。同じ機器で何枚か撮影する価値を、1枚だけの場合と比較する。

**入力形式**　撮影済み判定を `0`（白）と `1`（黒）の文字列で与える。長さ1～5。撮影前の2色は等確率。

**入力例**

```text
110
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
    std::cout << "guess=" << s.most_likely_label(label) << '\n';  // 0は白、1は黒。
}
```

**出力例**

```text
shots=3 one_gain=0.3 all_gain=0.396
p_black=0.8
guess=1
```

3枚の多数決が正しい確率は0.896なので、事前の0.5からの改善は0.396。一方、実際の `110` から得る黒の事後確率は0.8。今回は黒を表すラベル1を答える。全観測パターンにわたる平均と、今回だけの結果を区別できる。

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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>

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

    auto temperature = [&](std::size_t h) { return temperatures[h]; };  // 候補ごとの設定温度。
    const double estimate = s.mean(temperature);  // 実測後の重みで温度を平均する。
    std::cout << std::fixed << std::setprecision(3) << "mean=" << estimate << '\n';
}
```

**出力例**

```text
mean=20.045
```

`z` は「観測値と真の候補の差が、普段の誤差何個分か」を表す。この入力では18度と23度は実測値から等距離で、20度が最も有力になる。`mean` が返す20.045度には、ほかの二つの仮説の重みも反映されている。

### 11 単独では情報のない二つのランプを一緒に読む

ある設定では二つのランプが同じ色になりやすく、別設定では逆になりやすい。各ランプだけを見ると、どちらの設定でも半々。片方だけを読む方法と、同時に記録して組で読む方法を比較する。

**入力形式**　実測した二つのランプの値（各0または1）。設定0・1は等確率。同じ色になる確率は設定0で0.9、設定1で0.1。

**入力例**

```text
0 0
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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

好みの水準を0から `n-1` までの整数で表す。入力例では0～31である。「商品レベルがいくつまでなら好むか」を探るために、多数の境界から次の質問を選ぶ。共通の少数標本で候補を絞った結果を、この小さな例では全候補評価とも比較する。

**入力形式**　水準数 `n`（2～500）、粗評価の標本予算 `S≥1`、精査候補数 `F≥1`、乱数の初期シード。候補境界は1～`n-1`。

**入力例**

```text
32 6 3 42
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
    } else if (fast.screened > 0 && fast.evaluated < cuts.size()) {  // 一部の候補は未精査。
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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
        // 表示された質問値 q に対する実回答を、この例では actual から生成する。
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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
    std::cout << "color=" << s.most_likely_label(label) << '\n';  // 配線の違いをまとめて色を答える。
}
```

**出力例**

```text
reference reading=1
part reading=0
p_black=1
color=1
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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
#include <array>
#include <cstddef>
#include <iostream>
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
    const auto id = s.most_likely_hypothesis();  // 確定した種類を仮説番号で取り出す。
    std::cout << "test=" << (q == 0 ? "material" : names[material]) << " class=" << id << '\n';
}
```

**出力例**

```text
test=cloth_weave class=2
```

最初の回答が布なら、紙の試験は一度も候補に入らない。この運用は1問ごとの再選択。回答によって合法手が変わる全期間の最適計画を、残りの質問が常に使えることを仮定する先読みメソッドにそのまま渡すことはできない。

### 22 二つの検査を、結果を見る前にまとめて発注する

生産開始前に検査を2件まとめて発注する。最初の結果を見てから2件目を変えることはできない。そこで「同時発注する2件の組」を一つの質問とし、4通りの回答パターンを返す問題にする。

**入力形式**　規格段階0～3の事前重み4個（正）。個別検査1・2・3は「規格段階がその番号以上か」を正しく返す。選ぶ検査の組に順序はない。

**入力例**

```text
1 2 3 4
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 能動的クエリ選択の本体。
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

### 23 二つの境界を順に測って水位を絞る

水位は0〜7の8段階。境界を指定して「ここまで水が来ているか」を2回だけ測れる。どの水位も同じくらいありそうなら、測定後に残る不確かさを小さくするにはどうすればよいか。今回は一つに決めつけず、残る可能性を全部表示する。

**入力形式**　実験用の水位を表す整数1個（0〜7）。実際の水位は、質問が決まった後に回答を作るためだけに使う。

**入力例**

```text
5
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 質問の評価と仮説の重みの更新に使う。
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    std::size_t actual;  // 実験用の正解。セレクターには教えない。
    if (!(std::cin >> actual) || actual >= 8) return 1;
    auto test = [](std::size_t h, int cut) { return h >= static_cast<std::size_t>(cut); };
    ActiveQuerySelector s(8, 2, test);  // 水位0～7を等確率とし、回答は「以上」なら1。
    std::vector<int> cuts{1, 2, 3, 4, 5, 6, 7};
    for (std::size_t left = 2; left > 0; --left) {
        const auto r = s.select_plan(cuts, left);  // 残り全体で水位の情報量を最大にする。
        if (!r.best) return 1;  // 選べる質問がなければ添字は使えない。
        const auto i = r.best->index;  // 現在の候補列での位置。
        const auto q = cuts[i];
        const auto p = s.answer_probabilities(q);  // 質問する前の「未満、以上」の確率。
        const bool y = test(actual, q);  // 実機ではこの行を水位計の読み取りに置き換える。
        std::cout << "cut=" << q << " p_yes=" << p[1] << " y=" << y << '\n';
        if (!s.observe(q, y)) return 1;  // ここで初めて重みが変わる。
        cuts.erase(cuts.begin() + static_cast<std::ptrdiff_t>(i));  // 使用済みの位置を除く。
    }
    const auto w = s.weights();  // 水位の番号順に残った確率を参照する。
    for (std::size_t h = 0; h < w.size(); ++h)
        if (w[h] > 0) std::cout << "level=" << h << " p=" << w[h] << '\n';
}
```

**出力例**

```text
cut=4 p_yes=0.5 y=1
cut=6 p_yes=0.5 y=0
level=4 p=0.5
level=5 p=0.5
```

1回目は4以上、次に6未満と分かる。どちらの質問も、聞く前の回答1の確率が0.5になる。2問後は4と5が等確率で残る。`most_likely_hypothesis()` なら4が返るが、推定の幅も必要ならこの例のように `weights()` を読む。

### 24 単独では情報がないスイッチの不一致を調べる

3個のスイッチの状態を一つずつ読める。知りたいのは0番と1番が違う状態かどうか。2番は関係がない。どれを一つ読んでも残りが不明なので、不一致の確率は半分のままである。2回の読み取りをまとめて評価してみよう。

**入力形式**　右端から0番、1番、2番のオンをそれぞれ1、2、4として足した値（0〜7）。例えば5は0番と2番だけがオンである。

**入力例**

```text
5
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 質問の評価と仮説の重みの更新に使う。
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    std::size_t actual;
    if (!(std::cin >> actual) || actual >= 8) return 1;
    auto bit = [](std::size_t h, int j) { return (h >> j) & 1U; };  // 右端が0番のスイッチ。
    auto label = [&](std::size_t h) { return bit(h, 0) ^ bit(h, 1); };  // 不一致なら1。
    ActiveQuerySelector s(8, 2, bit);  // 3個のオン・オフの全8通り。1問で1個読める。
    std::vector<int> switches{2, 0, 1};  // 判定に無関係な2番を意図的に先頭に置く。
    const auto one = s.select_for_target(switches, label);  // 1問だけでは全て同点になる。
    std::cout << "one=" << switches[one.best->index] << " bits=" << one.best->gain << '\n';
    for (std::size_t left = 2; left > 0; --left) {
        const auto r = s.select_for_target_plan(switches, label, left);  // 組み合わせを考慮。
        const auto i = r.best->index;  // 常に候補があり、時間制限も設けていない。
        const int q = switches[i];
        std::cout << "read=" << q << " bits=" << r.best->gain << '\n';
        if (!s.observe(q, bit(actual, q))) return 1;  // 実際に読めた1個の状態だけを反映。
        switches.erase(switches.begin() + static_cast<std::ptrdiff_t>(i));
    }
    std::cout << "different=" << s.most_likely_label(label) << '\n';  // 不一致の有無を答える。
}
```

**出力例**

```text
one=2 bits=0
read=0 bits=1
read=1 bits=1
different=1
```

1問の評価では全て0ビットで、列の先頭にある2番を選ぶ。2問の評価では0番を先に選び、次に1番を読む。`^` は二つのビットが違うと1になる演算なので、入力例では不一致を表す1を答える。最初の1ビットは2問分、次の1ビットは残る1問分の見込みである。

### 25 二つの確認で待ち時間を予測する

整理券の待ち時間は2、3、5、12、13、30分のいずれかで等確率。案内係に「あと何分以上か」を2回まで確認できる。予測のずれを二乗した値の平均が小さくなるよう質問し、最後に小数も許して予測する。

**入力形式**　実演用のシナリオ番号（0〜5）。例えば0は待ち時間が2分のケース。質問で指定する境界の単位は分。

**入力例**

```text
0
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 質問の評価と仮説の重みの更新に使う。
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    std::size_t actual;
    if (!(std::cin >> actual) || actual >= 6) return 1;
    const std::array minutes{2, 3, 5, 12, 13, 30};  // 仮説番号から待ち時間への対応。
    auto value = [&](std::size_t h) { return minutes[h]; };  // 予測したい量は番号ではなく分。
    auto test = [&](std::size_t h, int q) { return value(h) >= q; };  // q分以上か。
    ActiveQuerySelector s(minutes.size(), 2, test);  // 各シナリオは等確率。
    std::vector<int> limits{3, 5, 12, 13, 30};
    for (std::size_t left = 2; left > 0; --left) {
        const auto r = s.select_for_squared_error_plan(limits, value, left);  // 最終誤差を評価。
        const auto i = r.best->index;  // 期限なし、候補あり。gain の単位は分の二乗。
        const int q = limits[i];
        const bool y = test(actual, q);
        std::cout << "limit=" << q << " yes=" << y << '\n';
        if (!s.observe(q, y)) return 1;  // 得られた回答で予測の重みを更新。
        limits.erase(limits.begin() + static_cast<std::ptrdiff_t>(i));
    }
    std::cout << "minutes=" << s.mean(value) << '\n';  // 小数の予測を許すなら重み付き平均。
}
```

**出力例**

```text
limit=12 yes=0
limit=5 yes=0
minutes=2.5
```

12分未満、続いて5分未満と分かると、2分と3分だけが残る。`mean(value)` の予測は2.5分である。候補番号を平均すると0.5となって単位が違う。計画と予測に同じ `value` を渡すことが大切である。

### 26 有料の質問を二回して扉を選ぶ

扉A、B、C、Dを順に0、1、2、3とする。景品はどれか1枚の奥にあり、各扉の確率は等しい。番号が指定した境界以上かを必ず2回聞き、最後に1枚を開ける。外すと100点を失い、境界1、2、3の料金は順に1、0、2点である。質問を出力してから返事を読むため、対話問題に近い形で使える。

**入力形式**　選ばれた2問への実回答を順に2個。はいなら1、いいえなら0。実際の対話では相手の規約に合わせ、質問以外の表示は標準エラーなどに分ける。

**入力例**

```text
1 0
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 質問の評価と仮説の重みの更新に使う。
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    const std::array doors{'A', 'B', 'C', 'D'};  // 最終行動は1枚の扉を開けること。
    auto test = [](std::size_t h, std::size_t cut) { return h >= cut; };  // 扉番号が境界以上か。
    auto loss = [&](char door, std::size_t h) { return door == doors[h] ? 0 : 100; };
    auto cost = [](std::size_t cut) { return std::array{0, 1, 0, 2}[cut]; };  // 境界1,2,3の料金。
    ActiveQuerySelector s(4, 2, test);  // 中身のある扉は等確率。
    std::vector<std::size_t> cuts{1, 2, 3};
    int paid = 0;
    for (std::size_t left = 2; left > 0; --left) {
        const auto r = s.select_for_decision_plan(cuts, doors, loss, left, cost);  // 手数、費用の順。
        if (!r.best) return 1;  // 未評価なら質問を取り出さない。
        const auto i = r.best->index;  // 質問の位置を取得する。
        const auto cut = cuts[i];
        std::cout << "ask=" << cut << " score=" << r.best->score << std::endl;  // 質問を送る。
        std::size_t y;
        if (!(std::cin >> y) || y > 1) return 1;  // 送った質問に対する実回答だけを読む。
        paid += cost(cut);  // 実際の経路で支払った料金を別に記録。
        if (!s.observe(cut, y)) return 1;  // 矛盾した回答ならここで終了する。
        cuts.erase(cuts.begin() + static_cast<std::ptrdiff_t>(i));
    }
    const auto d = s.decide(doors, loss);  // 最終行動の期待損失に支払い済みの料金は含まない。
    std::cout << "door=" << doors[d.index] << " loss=" << d.expected_loss
              << " paid=" << paid << '\n';
}
```

**出力例**

```text
ask=2 score=73.5
ask=3 score=48
door=C loss=0 paid=2
```

最初の境界2が「いいえ」なら次は境界1、「はい」なら境界3で場所が決まる。今すぐ開ける場合の期待損失は75で、料金の見込みは $(1+2)/2=1.5$。最初の `score` は73.5である。

入力例は「はい、いいえ」なのでCを開ける。実際に支払う料金は2、開け間違いの期待損失は0。2問目の `score=48` は残りの判断を50点改善し、料金が2点かかるという意味である。最初の73.5に加算しない。

### 27 需要を聞いて仕入れの利益を最大にする

商品を1個2円で仕入れ、5円で売る。売れ残りに価値はない。需要が10、30、50、80個の相対重みは順に2、4、3、1。無料調査を2回行ってから、20、40、60個の中で最も期待利益が高い仕入れ量を選ぶ。需要を正確に当てること自体には賞金がない。

**入力形式**　実演用の需要シナリオ番号（0〜3）。入力例の2は需要50個を表す。

**入力例**

```text
2
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 質問の評価と仮説の重みの更新に使う。
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>
#include <algorithm>

int main() {
    std::size_t actual;
    if (!(std::cin >> actual) || actual >= 4) return 1;
    const std::array demand{10, 30, 50, 80};
    const std::array orders{20, 40, 60};  // 仕入れ可能な数量。
    auto test = [&](std::size_t h, int q) { return demand[h] >= q; };  // 需要の下限を確認。
    auto loss = [&](int order, std::size_t h) {  // 利益を最大化するため、符号を反転して渡す。
        return 2 * order - 5 * std::min(order, demand[h]);
    };
    ActiveQuerySelector s(std::array{2, 4, 3, 1}, 2, test);  // 需要順の相対重み。
    std::vector<int> cuts{30, 50, 80};
    const auto now = s.decide(orders, loss);  // 何も聞かずに発注した場合。
    std::cout << "before=" << orders[now.index] << " profit=" << -now.expected_loss << '\n';
    for (std::size_t left = 2; left > 0; --left) {
        const auto r = s.select_for_decision_plan(cuts, orders, loss, left);  // 調査費用は0。
        const auto i = r.best->index;  // 期限なしで残り候補から選んだ位置。
        const int q = cuts[i];
        std::cout << "ask=" << q << " gain=" << r.best->gain << '\n';
        if (!s.observe(q, test(actual, q))) return 1;  // 調査結果で需要の見込みを更新。
        cuts.erase(cuts.begin() + static_cast<std::ptrdiff_t>(i));
    }
    const auto d = s.decide(orders, loss);  // 同じ行動候補と損失で発注する。
    std::cout << "order=" << orders[d.index] << " profit=" << -d.expected_loss << '\n';
}
```

**出力例**

```text
before=40 profit=70
ask=30 gain=17
ask=50 gain=11.25
order=60 profit=142.5
```

質問前は40個を仕入れたときの平均利益が70円。2問の価値は平均17円である。実際に30個以上、50個以上と分かった後は、需要50個と80個が重み3対1で残る。60個を仕入れると利益は130円または180円で、平均142.5円になる。`loss` に渡したのは利益の符号を反転した値なので、利益の表示では `-d.expected_loss` とする。

### 28 温度の境界を絞ってから先読みする

温度を0〜15の16段階で管理し、「指定した段階以上か」を2回測れる。境界は1〜15の15個。先読みが高価なので、1問だけの情報利得で境界を絞る。本例では全候補版とも比べ、仮説を全て使っても候補を絞る影響が残ることを確かめる。

**入力形式**　標本予算 `samples` と精査候補数 `finalists` は正の整数。最後に乱数器の種（`unsigned` の範囲）を与える。

**入力例**

```text
16 1 42
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 質問の評価と仮説の重みの更新に使う。
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>
#include <random>

int main() {
    std::size_t samples, finalists;
    unsigned seed;
    if (!(std::cin >> samples >> finalists >> seed) || !samples || !finalists) return 1;
    std::mt19937 rng(seed);
    auto test = [](std::size_t h, std::size_t q) { return h >= q; };  // 温度段階が境界以上か。
    ActiveQuerySelector s(16, 2, test);  // 0～15の16段階。
    std::vector<std::size_t> cuts;
    for (std::size_t i = 1; i < 16; ++i) cuts.push_back(i);
    const auto r = s.select_screened_plan(cuts, samples, finalists, 2, rng);  // 2問分の計画。
    if (!r.best) return 1;  // 期限などで結果がなければ参照しない。
    std::cout << "shortlist=" << cuts[r.best->index] << '\n';  // 添字は元の列のもの。
    std::cout << r << '\n';  // turns、screened、evaluated、approximate も確認する。
    const auto full = s.select_plan(cuts, 2);  // 比較用に、絞らない場合も計算する。
    std::cout << "full=" << cuts[full.best->index] << " bits=" << full.best->gain << '\n';
}
```

**出力例**

```text
shortlist=7
best={index=6, gain=1.27178, score=1.27178}, evaluated=2, timed_out=false, turns=2, screened=15, approximate=false
full=8 bits=2
```

この入力の標本予算16は有効仮説数と同じなので、最初の順位付けに全仮説が使われる。`finalists=1` でも手数が2なので2候補が残る。境界7と8の両方を使う場合、順序は同点で、元の列で先にある7が選ばれる。残る区間の大きさは7、1、8。全候補なら境界8の後に4か12を選んで4段階ずつに分けられる。`approximate=false` でも、この差は残る。

### 29 追加質問ができないときの四つの答え方

計測が終了し、値が0、10、20の3通りに絞られた。仮説番号を当てる場合、区分を当てる場合、実数を予測する場合、許された3個の値から選ぶ場合で、何を提出すべきか比べる。

**入力形式**　値0、10、20の順に非負の整数重みを3個（`int` の範囲）。少なくとも1個を正とする。すでに観測で更新したセレクターがあれば再構築せず、同じ判断用メソッドを呼べる。

**入力例**

```text
40 35 25
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 質問の評価と仮説の重みの更新に使う。
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>
#include <algorithm>

int main() {
    std::array<int, 3> weights{};
    if (!(std::cin >> weights[0] >> weights[1] >> weights[2])) return 1;
    if (std::ranges::min(weights) < 0 || std::ranges::max(weights) == 0) return 1;
    auto test = [](std::size_t h, std::size_t q) { return h >= q; };
    ActiveQuerySelector s(weights, 2, test);  // ここでは追加の測定ができない。
    const std::array levels{0, 10, 20};  // 予測対象の量。提出可能な値もこの3種類だけ。
    auto value = [&](std::size_t h) { return levels[h]; };
    auto group = [](std::size_t h) { return h == 0 ? 10 : 20; };  // 0は区分10、残りは区分20。
    auto loss = [&](int x, std::size_t h) {  // 許された値から二乗誤差の小さいものを選ぶ。
        const int error = x - value(h);
        return error * error;
    };
    std::cout << "hypothesis=" << s.most_likely_hypothesis() << '\n';  // 単独で最多の仮説番号。
    std::cout << "group=" << s.most_likely_label(group) << '\n';  // 合計で最多の区分の値。
    std::cout << "mean=" << s.mean(value) << '\n';  // 実数を自由に答えられるならこの値。
    const auto d = s.decide(levels, loss);  // 提出可能な行動だけを比較。
    std::cout << "submit=" << levels[d.index] << " loss=" << d.expected_loss << '\n';
}
```

**出力例**

```text
hypothesis=0
group=20
mean=8.5
submit=10 loss=65
```

| 求めるもの | 結果 | 理由 |
|---|---:|---|
| 仮説番号 | 0 | 単独で最大の重み40 |
| 区分の値 | 20 | 値10と20をまとめると重み60 |
| 制約のない実数 | 8.5 | 0、10、20の重み付き平均 |
| 提出できる値 | 10 | 8.5に最も近く、期待二乗誤差は $0.4\cdot 100+0.35\cdot 0+0.25\cdot 100=65$ |

区分IDと提出値に同じ数字があっても、その意味は別である。`decide` が返すのは位置1であり、提出する数値は `levels[1]` の10となる。

### 30 追加検査を省ける条件を表す

製品の型は0、1、2で、事前の重みは2、1、1。型を間違えると損失100。型が1以上かの検査は料金1、2以上かの検査は料金2。最大2回まで調べられるが、型が分かったら追加費用を払いたくない。時間経過で状況が変わらず、検査をしない枠があってよい場合を扱う。

**入力形式**　実演用の型番号を1個（0〜2）。出力の `slot=0` は検査を見送る枠、1と2はその境界での検査を表す。

**入力例**

```text
0
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 質問の評価と仮説の重みの更新に使う。
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    std::size_t actual;
    if (!(std::cin >> actual) || actual >= 3) return 1;
    auto test = [](std::size_t h, int q) { return q == 0 ? false : static_cast<int>(h) >= q; };
    auto cost = [](int q) { return q; };  // 0は何もせず、必ず回答0、料金も0。
    const std::array actions{0, 1, 2};
    auto loss = [](int a, std::size_t h) { return a == static_cast<int>(h) ? 0 : 100; };
    ActiveQuerySelector s(std::array{2, 1, 1}, 2, test);  // 3種類の製品の初期重み。
    std::vector<int> tests{1, 2, 0, 0};  // 実検査を先に並べ、空き枠を手数と同じ数だけ置く。
    for (std::size_t left = 2; left > 0; --left) {
        const auto r = s.select_for_decision_plan(tests, actions, loss, left, cost);  // 枠数は固定。
        const auto i = r.best->index;  // 空き枠も候補なので、期限なしなら結果がある。
        const int q = tests[i];
        std::cout << "slot=" << q << " score=" << r.best->score << '\n';
        if (q != 0 && !s.observe(q, test(actual, q))) return 1;  // 空き枠では観測しない。
        tests.erase(tests.begin() + static_cast<std::ptrdiff_t>(i));  // 空き枠も1位置を消費。
    }
    const auto d = s.decide(actions, loss);  // 未使用枠があっても同じ基準で提出。
    std::cout << "type=" << actions[d.index] << '\n';
}
```

**出力例**

```text
slot=1 score=48
slot=0 score=0
type=0
```

先読みが使う2枠のそれぞれに、費用0で必ず回答0の候補を用意しておく。まず1以上か調べると、半分の確率で型0に決まる。残る半分のときだけ料金2の検査が必要で、料金の平均は $1+0.5\cdot 2=2$。質問前の期待損失50からこれを引き、最初の `score` は48になる。

入力例の答えは「いいえ」なので、2枠目は空ける。入力を2に変えると、2枠目で実際に検査する。空き枠も1位置だけ消す。空き枠を一度選んだだけで、後続の全ての枠まで不要とは限らない。

### 31 ParticleFilter と併用して移動する台車の区画を当てる

倉庫の台車が、0～7の番号の付いた8地点を順に巡回する。台車は1回の測定につき1地点進み、7の次は0に戻る。初期位置は8地点のどこも同じ確率である。各回の目標は、**移動直後の台車がいる区画を一つ答えて、当たる確率を高くすること**。回答するときは、同じ区画にある二つの地点を区別しなくてよい。

| 区画 | 含まれる地点 | その区画のセンサーの正答率 |
|---|---|---|
| 0 | 0、1 | 95% |
| 1 | 2、3 | 90% |
| 2 | 4、5 | 85% |
| 3 | 6、7 | 80% |

各回に使えるセンサーは一つ。センサーを選び、台車が1地点進んでから「この区画にいるか？」を測る。各センサーは表の確率で正しく答え、残りの確率で逆を答える。誤りは測定ごとに独立とする。使ったセンサーを次の回も選べる。

**何を粒子に持たせるか。** 区画0にいるとだけ分かっても、地点0から進めばまだ区画0、地点1から進めば区画1である。そこで `ParticleFilter` の粒子には地点を保存する。`ActiveQuerySelector` には、各粒子が次に入る区画を `label` で伝え、`select_for_accuracy` で今回の正答率の改善を比べる。粒子番号を答えにすると、同じ区画を示す粒子が別々の答えになってしまう。

**入力形式**　測定回数 `t`（正の整数）に続き、実際の回答を順に `t` 個与える。`1` は「いる」、`0` は「いない」。各回答は、その回にプログラムが選んだセンサーからの返事である。例では再現用に乱数の種を42に固定する。実機ではセンサーを選んでから測定して回答を受け取る。

**入力例**

```text
3
0 1 0
```

**コード**

`active_query_selector_v18.hpp` と [particle_filter_v12.hpp](./particle_filter_v12.hpp) を `example.cpp` と同じフォルダに置く。第3章冒頭のコマンドで実行できる。

```cpp
#include "active_query_selector_v18.hpp"  // 質問の比較に使う。
#include "particle_filter_v12.hpp"        // 地点と重みの管理に使う。
#include <algorithm>
#include <array>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <random>

struct Cart {
    using Particle = int;  // 1粒子は、台車がいると仮定した地点0～7。
    struct Observation {
        int sensor;  // 実際に選んだ区画の番号。
        int answer;  // 1 は「いる」、0 は「いない」。
    };

    Particle sample(std::mt19937_64& rng) const {
        return static_cast<int>(rng() % 8);  // 初期地点を等確率で引く。
    }

    static int next(int x) {
        return (x + 1) % 8;  // 質問の比較と実際の移動で同じ規則を使う。
    }

    static double yes(int x, int sensor) {
        constexpr std::array accuracy{0.95, 0.90, 0.85, 0.80};
        const double a = accuracy[sensor];
        return x / 2 == sensor ? a : 1.0 - a;  // 測定時の地点から回答1の確率を返す。
    }

    void transition(Particle& x, const Observation&, std::mt19937_64&) const {
        x = next(x);  // pf.observe が尤度の計算前に1回進める。
    }

    double likelihood(int x, const Observation& o) const {
        const double p = yes(x, o.sensor);  // x はすでに移動後。ここでは進めない。
        return o.answer == 1 ? p : 1.0 - p;  // 実際の回答が出た確率。
    }
};

int main() {
    int t;
    if (!(std::cin >> t) || t < 1) return 1;

    ParticleFilter<Cart>::Param param;  // transition を持つので動的な状態を扱う。
    param.count = 4096;                 // 地点の分布を4096個の粒子で近似する。
    param.ess_ratio = 0.8;              // 有効サンプルサイズが粒子数の80%未満なら再抽出。
    ParticleFilter<Cart> pf(Cart{}, param, std::mt19937_64{42});  // 初期粒子を生成する。

    auto future = [&pf](std::size_t h) {
        return Cart::next(pf.particles()[h]);  // 最新の粒子から次の地点を計算するだけ。
    };
    auto predict = [&](std::size_t h, int sensor) {
        return Cart::yes(future(h), sensor);  // 移動後に回答1が出る確率を返す。
    };
    auto label = [&](std::size_t h) {
        return future(h) / 2;  // 当てたいのは測定時の区画。粒子番号では集計しない。
    };

    const std::array sensors{0, 1, 2, 3};
    ActiveQuerySelector selector(pf.weights(), 2, predict);  // 通常の重みと回答数を渡す。
    std::cout << std::fixed << std::setprecision(3);

    for (int i = 0; i < t; ++i) {
        if (i > 0) selector.reset(pf.weights());  // 前回の観測を反映した重みを読み直す。

        const auto r = selector.select_for_accuracy(sensors, label);  // 今回の正答率で比較。
        if (!r.best) return 1;                                      // 候補がなければ終了。
        const int sensor = sensors[r.best->index];                  // 選ばれたセンサー。

        int answer;
        if (!(std::cin >> answer) || (answer != 0 && answer != 1)) return 1;

        const auto update = pf.observe({sensor, answer});  // 移動と観測を一度だけ反映する。
        if (!update.ok) return 1;                          // 更新できなければ先に進まない。

        std::array<double, 4> mass{};
        pf.for_each_weighted([&](int x, double w) {  // 更新後の全粒子を読む。
            mass[x / 2] += w;                       // 今いる区画ごとに重みを足す。
        });
        const auto best = std::max_element(mass.begin(), mass.end());
        std::cout << "sensor=" << sensor
                  << " zone=" << (best - mass.begin())
                  << " prob=" << *best
                  << " resampled=" << update.resampled << '\n';  // 再抽出した回は1。
    }
}
```

**出力例**

```text
sensor=0 zone=2 prob=0.335 resampled=0
sensor=2 zone=2 prob=0.728 resampled=1
sensor=2 zone=3 prob=0.687 resampled=1
```

**出力の読み方**　`sensor` は調べた区画、`zone` は回答を受け取ってから選んだ区画、`prob` はその区画に集まった重みの合計である。初回は区画0で「いない」と聞き、区画2を答える。2回目は区画2で「いる」と聞き、その区画の確率が約72.8%になる。3回目は同じセンサーから「いない」と返る。台車はその間にも進んでいるので、今度は区画3が最も有力になる。

**なぜ2回目はセンサー2を選ぶのか。** 2回目の移動後に各区画にいる確率を、測定前の粒子から見積もると、区画0から順に約16.6%、18.7%、32.1%、32.6%となる。何も聞かずに区画3を答えると、当たる確率は約32.6%。ここで区画2のセンサーが「いる」と言えば区画2、「いない」と言えば区画3を答える。正しく答えられる確率は、丸めた値を使うと $0.321\cdot 0.85+0.326\cdot 0.85=0.54995$ で約55%になる。区画3のセンサーは正答率が80%なので、この二つを見分けるには区画2のセンサーが有利である。区画0と1のセンサーは精度が高くても、ここでは区画2と3を見分けられない。

この例では区画と確率を両方表示するため、更新後の粒子を区画ごとに集計している。区画だけが必要なら、`selector.reset(pf.weights())` で同期し、`pf.particles()[h] / 2` を返す現在地点用のラベル関数を `most_likely_label` に渡せる。質問選択用の `label` は次の地点を表すため、更新後の提出には使わない。

#### 組み合わせるときの確認点

- **予測と更新を同じ時刻にそろえる。** 地点1にいる粒子なら、質問の比較中は地点2を仮定し、`predict` も `label` も区画1を使う。実際の粒子はまだ地点1である。`pf.observe` 内の `transition` が地点2に進め、その後に `likelihood` が呼ばれる。更新後の集計に `future` を使うと、さらに1回進んだ地点を答えてしまう。
- **重みと粒子を対応させる。** 有効サンプルサイズは、少数の粒子に重みが集中するほど小さくなる指標。この例では `pf.observe` の開始時に基準を下回ると、有力な粒子を複製してから移動する。`resampled=1` がその印である。古い粒子一覧を保存したまま新しい重みを組み合わせない。例では `pf` を参照し、毎回 `pf.particles()` から読む。
- **更新の担当を決める。** `selector.reset` は重みの読み直しで、実回答は `pf.observe` にだけ渡す。`selector.observe` だけでは粒子は動かない。両方で重みを別々に更新する必要もない。
- **数値の意味を区別する。** `r.best->gain` は回答を得る前に見積もった今回の正答率の改善量、`prob` は実回答を得た後の推定確率である。粒子は標本なので、同じ初期確率でも個数にはばらつきがある。粒子数や乱数の種が変われば質問や推定値も変わり得る。
- **移動先がランダムな場合。** この例の `next` では移動先が一つに決まる。例えば「停止」と「1地点進む」の両方が起こり得るなら、質問を比較するために各粒子を2通りに分け、元の重みにそれぞれの移動確率を掛ける方法がある。分けた後の地点から回答確率と区画を計算する。候補を評価するたびに `predict` や `label` の中で別々に乱数を引くと、同じ粒子でも評価に使う地点が食い違う。

### 32 先読みの手数と実行時間を測る

水位を0〜127の128段階で表す。センサーは「水位は指定した境界以上か」に対して、毎回独立に12.5%の確率で逆の答えを返す。選べる境界は10、20、…、100の10個。どの水位と境界の組み合わせでも、「はい」「いいえ」の両方が起こり得る。質問を1回選ぶのに50 ms使えるとしたら、何問先まで調べられるだろうか。

**入力形式**　試す最大の深さを1〜4の整数で指定する。意図せず長い計測を始めないよう、この例に限って上限を4とした。毎回同じ水位分布から計算し、センサーへの問い合わせは行わない。

**入力例**

```text
4
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 質問ごとの情報利得を先読みする。
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <iomanip>
#include <iostream>

int main() {
    std::size_t limit;
    if (!(std::cin >> limit) || limit < 1 || limit > 4) return 1;  // この計測例だけの上限。
    const std::array<std::size_t, 10> cuts{10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
    auto predict = [](std::size_t h, std::size_t cut) {  // 水位 h が境界 cut 以上かを測る。
        return h >= cut ? 0.875 : 0.125;  // 回答1が返る確率。各回の誤差は独立とする。
    };
    ActiveQuerySelector s(128, 2, predict);  // 水位は0～127の等確率、回答は0か1。
    using Clock = std::chrono::steady_clock;
    std::size_t paths = 1;  // まだ何も聞いていないとき、空の経路が1本ある。

    for (std::size_t d = 1; d <= limit; ++d) {
        paths *= (cuts.size() - d + 1) * 2;  // 残った質問の数と、回答の種類数を掛ける。
        std::array<double, 7> ms{};
        for (std::size_t i = 0; i < ms.size(); ++i) {
            const auto start = Clock::now();
            const auto r = s.select_plan(cuts, d);  // 期限なしでこの深さだけを評価する。
            const auto stop = Clock::now();
            if (!r.best || r.timed_out || r.turns != d || r.evaluated != cuts.size()) {
                return 1;  // この例では全10候補を指定の深さで調べた結果だけを採用する。
            }
            ms[i] = std::chrono::duration<double, std::milli>(stop - start).count();
            if (i == 0) {
                std::cout << "turns=" << r.turns << " paths=" << paths  // 末端の経路数の概算。
                          << " gain=" << std::fixed << std::setprecision(4)
                          << r.best->gain << '\n';  // 最初の1問から最後までの情報利得（ビット）。
            }
        }
        std::sort(ms.begin(), ms.end());
        std::cerr << "turns=" << d << " median_ms=" << ms[ms.size() / 2] << '\n';
        // 実際の質問は送らない。observe を呼ばず、どの深さも同じ重みで比べる。
    }
}
```

**標準出力例**

```text
turns=1 paths=20 gain=0.4548
turns=2 paths=360 gain=0.9075
turns=3 paths=5760 gain=1.3501
turns=4 paths=80640 gain=1.7193
```

`turns` は結果を評価した深さ、`paths` は全候補と全回答を展開したときの末端の経路数、`gain` はその深さまでの情報利得である。`paths` は[2.6節](#26-先読みの手数の目安)の式でこのプログラムが計算した値である。ライブラリの `r.evaluated` は各行とも10になる。これは、最初の質問として10候補をすべて比較できたことを表す。

**計測結果の読み方**　標準エラー出力に、各深さで7回測った時間の中央値をミリ秒単位で出す。7個を小さい順に並べた4番目が中央値である。次の表は Linux、AMD EPYC 7763、GCC 14.2、C++20、`-O2`、単一スレッドで、このプログラムを3回実行したときの中央値の範囲である。

| 先読み | 経路数 | 前の深さからの経路数の倍率 | 実測時間 |
|---:|---:|---:|---:|
| 1問 | 20 | — | 約0.0139〜0.014 ms |
| 2問 | 360 | 18倍 | 約0.0893〜0.0904 ms |
| 3問 | 5,760 | 16倍 | 約1.21〜1.31 ms |
| 4問 | 80,640 | 14倍 | 約17.4〜18 ms |

2問で約0.089 msとすると、3問は $0.089\cdot 16=1.424$ ms と見積もれる。次に3問の実測値を約1.2 msとすると、4問の目安は $1.2\cdot 14=16.8$ ms になる。**この例なら、50 msの予算で4問先まで試せる。** 1問版は専用の評価処理を使うので、時間の見積もりには2問以上の実測値を使おう。

実際に使うときは `predict`、重み、質問列、選択メソッドを本番に合わせる。計測用の7回のループは外し、選択は1回だけ行う。厳しい期限には[例14](#14-画面の応答期限を守り評価が間に合わなければ既定質問を使う)のように `Options` を渡す。期限ありでは浅い深さから順に調べるため、期限なしで測った時間には余裕を持たせる。`best` が空の場合の代替手も決めておく。

### 33 多数の質問を残り時間に合わせて絞る

水位は0〜4095の整数で、どの水位も最初は同じ確率とする。境界1〜4095の中から「水位はこの境界以上か」と16回聞ける。センサーは毎回独立に8回に1回の確率で逆の回答を返す。一度使った境界は再使用できない。

この例の目的は、水位全体の不確かさを減らすこと。候補4,095個のうち、標本で1問の情報量を見積もって12個まで残し、そこで2問先まで読む。1問だけ実行したら、実回答に合わせて**未使用の全候補から**選び直す。最後に最有力の水位も表示する。番号を的中させる確率の最大化と情報量の最大化は区別しよう。

**入力形式**　1行目は質問の選択に使える共通の時間予算（マイクロ秒）と実演用の真の水位。予算は0〜1,000,000,000、再現用の `-1` は期限なし。2行目は16回分の誤りの有無で、0なら正しい返事、1なら逆の返事とする。真の水位と誤りの有無は、選ばれた質問に対する返事を作るときだけ使う。実機ではその部分を送受信に置き換える。

**入力例**

```text
-1 2731
0 0 1 0 0 0 0 0 0 1 0 0 0 0 0 0
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 多数の質問を絞り、先頭の1問を選ぶ。
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <random>
#include <vector>

int main() {
    using Size = std::size_t;
    using Clock = std::chrono::steady_clock;
    using Us = std::chrono::microseconds;
    constexpr Size n = 4096;
    std::int64_t budget_us;
    Size truth;
    std::array<Size, 16> flips{};
    if (!(std::cin >> budget_us >> truth) || budget_us < -1 || budget_us > 1000000000 || truth >= n) return 1;
    for (Size& f : flips) if (!(std::cin >> f) || f > 1) return 1;

    auto predict = [](Size h, Size q) { return h >= q ? 0.875 : 0.125; };  // 「はい」の確率。
    ActiveQuerySelector s(n, 2, predict);  // 水位0〜4095を等確率とする。
    std::vector<Size> cuts(n - 1);
    std::iota(cuts.begin(), cuts.end(), Size{1});  // 境界1〜4095を各1回使える。
    std::mt19937 rng(42);  // 標本抽出用。毎回作り直さない。
    const auto end = Clock::now() + Us(std::max<std::int64_t>(0, budget_us));
    Size timeouts = 0, fallback = 0;
    for (Size t = 0; t < flips.size() && !cuts.empty(); ++t) {
        const Size left = flips.size() - t;  // 今回を含めた残り回数。
        const Size depth = std::min({Size{2}, left, cuts.size()});  // 最後は1問だけ。
        decltype(s)::Options opt;  // 入力が -1 なら期限なしで再現用に実行する。
        if (budget_us >= 0) {
            const auto remaining = std::chrono::duration_cast<Us>(end - Clock::now()).count();
            opt.deadline = end;  // 先読み用に決めた全体の期限は延長しない。
            opt.time_limit_us = std::max<std::int64_t>(0, remaining) / static_cast<std::int64_t>(left);
        }
        // 全仮説の情報量が目的。標本予算64、最大12候補に絞り、今回を含めて最大2問先を読む。
        const auto r = s.select_screened_plan(cuts, 64, 12, depth, rng, opt);
        timeouts += r.timed_out;  // 時間切れでも完了した候補が残ることがある。
        fallback += !r.best;  // 完了候補がないときだけ代替位置を使う。
        const Size i = r.index_or(cuts.size() / 2);  // 元の非空の列内の位置。代替は中央の位置。
        const Size q = cuts[i];  // 実機に送るのは境界の値。
        const Size y = Size(truth >= q) ^ flips[t];  // 模擬回答。実機なら送った後に読み取る。
        std::cout << q << (t + 1 == flips.size() ? '\n' : ' ');
        if (!s.observe(q, y)) return 1;  // 実際に聞いた1問だけを反映する。
        cuts.erase(cuts.begin() + static_cast<std::ptrdiff_t>(i));  // 他の候補は次回も使える。
    }
    std::cout << "guess=" << s.most_likely_hypothesis() << '\n';  // 最後の観測後の最有力水位。
    std::cout << "timeouts=" << timeouts << " fallback=" << fallback << '\n';
}
```

**出力例**

```text
2025 2911 2405 2117 2281 2376 2577 2793 2670 2740 2780 2757 2744 2716 2741 2729
guess=2740
timeouts=0 fallback=0
```

**出力の読み方**　1行目は実際に聞いた16個の境界、`guess` は最後の観測後の最有力水位。`timeouts` は時間切れの回数、`fallback` は評価済みの候補がなく代替質問を使った回数である。選択に乱数を使うため、再現するには同じ処理系、乱数の種、候補順を使う。

- **時間を分ける。** 例えば `80000` なら初回の目安は5,000マイクロ秒。以降は共通の期限までの残り時間を残り回数で割る。実時間の計測なので、ループ中の入出力や観測更新の時間も経過する。本番では通信、最終判断、提出の時間を先に確保し、選択用の期限を早めに設定する。各ターンで別の上限があれば `time_limit_us` をさらにその値以下にする。
- **途中でも結果を使う。** `timed_out` が真でも `best` があればその質問を使う。`approximate()` が真なら、返った利得は標本による推定値。偽でも12候補に絞った影響は残り得る。入力の `-1` を `0` に変えると、16回とも代替質問になり、`timeouts=16 fallback=16` を確認できる。ここでは時間切れ後も質問の送信が可能な模擬環境を想定している。提出そのものに締め切りがある問題では、送信や終了処理が間に合うように打ち切る。
- **深さを抑える。** `turns` に残り16回を渡すと、指定した `finalists=12` も少なくとも16まで増える。`turns=2` なら、12候補の中で次の回答に応じた2問目を選べる。最後は1問版になる。期限が短い場合はまず `r.turns` と `r.evaluated` を記録し、2問の候補比較が終わらなければ1問版も試す。

### 34 水位の分布に沿って候補を残し設定値を決める

水位は0〜127の整数で等確率。センサーの誤り率は例33と同じで、使える境界は1〜127。8回質問した後に、ポンプの設定を16、48、80、112から一つ選ぶ。真の水位と設定値の差の絶対値が損失になる。質問費用は0で、8回とも質問する。

例えば真の水位が83なら、設定80では3点、設定112では29点を失う。目標は8問後の平均損失を小さくすること。質問には `select_for_decision` と `select_for_decision_plan`、最後の判断には `decide` を使う。

**どの質問を残すか。** 1問で最良の境界を一つ確保する。その上で、水位が境界未満である確率が、指定した割合に近くなるように境界を選ぶ。例えば `width=8` なら $1/8,2/8,\ldots,7/8$ に近い7個も残す。最初の等確率分布では16、32、48、64、80、96、112になる。1問で最良の境界64はこの中にあるので、重複を除くと初回は7候補。境界64のすぐ近くばかりを残すより、「はい」なら高い所を、「いいえ」なら低い所を追加で調べやすくなる。

**入力形式**　1行目は残す候補数の上限 `width`（2〜16）、深さの上限 `limit`（1〜3）、実演用の真の水位。2行目は8回分の誤りの有無で、0は正しく、1は逆に答える。`limit=1` は全候補で1問ずつ選ぶ比較用。これらの上限はこの例の実行時間を抑えるためのもの。

**入力例**

```text
8 2 83
0 0 1 0 0 0 0 0
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 水位を観測して、最後に設定値を一つ決める。
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <vector>

int main() {
    using Size = std::size_t;
    int width;
    Size limit, truth;
    std::array<Size, 8> flips{};
    if (!(std::cin >> width >> limit >> truth) || width < 2 || width > 16 ||
        limit < 1 || limit > 3 || truth >= 128) return 1;
    for (Size& f : flips) if (!(std::cin >> f) || f > 1) return 1;

    const std::array actions{16, 48, 80, 112};  // 最終的な設定値の候補。質問の候補とは別。
    auto loss = [](int a, Size h) { return std::abs(a - static_cast<double>(h)); };  // ずれの絶対値。
    auto predict = [](Size h, Size q) { return h >= q ? 0.875 : 0.125; };  // 回答1の確率。
    ActiveQuerySelector s(128, 2, predict);  // 水位0〜127を等確率とする。
    std::vector<Size> cuts(127);
    std::iota(cuts.begin(), cuts.end(), Size{1});  // 境界1〜127を各1回使える。

    for (Size t = 0; t < flips.size(); ++t) {
        const Size left = flips.size() - t;
        const auto one = s.select_for_decision(cuts, actions, loss);  // 全候補で1問先を比較。費用は0。
        if (!one.best) return 1;  // 位置を使う前に完了候補の有無を確認する。
        Size q = cuts[one.best->index];  // 先読みを省くときにも使える質問値。

        if (left > 1 && limit > 1) {
            const auto w = s.weights();  // 現在の分布。次の observe より前に使い終える。
            std::array<double, 129> cdf{};
            std::partial_sum(w.begin(), w.end(), cdf.begin() + 1);  // cdf[x] は水位が x 未満の確率。
            std::vector<Size> pool{q};  // 今すぐ有用な質問を必ず含める。
            for (int j = 1; j < width; ++j) {
                const double target = double(j) / width;
                auto diff = [&](Size x) { return std::abs(cdf[x] - target); };
                pool.push_back(*std::ranges::min_element(cuts, {}, diff));  // 未使用の境界から選ぶ。
            }
            std::ranges::sort(pool);
            pool.erase(std::unique(pool.begin(), pool.end()), pool.end());  // 同じ境界の重複を除く。
            const Size d = std::min({limit, left, pool.size()});  // 候補を超える質問は計画しない。
            if (d >= 2) {
                const auto r = s.select_for_decision_plan(pool, actions, loss, d);  // 絞った中で損失を評価。
                if (r.best) q = pool[r.best->index];  // この添字は pool 内。元の cuts には使えない。
            }
        }

        const Size y = Size(truth >= q) ^ flips[t];  // 実機なら決まった q だけを送り、回答を読む。
        std::cout << q << (t + 1 == flips.size() ? '\n' : ' ');
        if (!s.observe(q, y)) return 1;  // 1回の実測で分布を更新し、次回は候補を作り直す。
        cuts.erase(std::ranges::find(cuts, q));  // 境界値が一意なので、使用した値を検索して消せる。
    }
    const auto d = s.decide(actions, loss);  // 8回目の観測まで反映した後で最終判断する。
    std::cout << "setting=" << actions[d.index] << " expected_loss="  // index は行動列の位置。
              << std::fixed << std::setprecision(3) << d.expected_loss << '\n';  // 観測後の平均損失。
}
```

**出力例**

```text
64 82 96 98 97 95 71 1
setting=80 expected_loss=9.630
```

**出力の読み方**　1行目は送った境界値の列。`setting` は提出する設定値で、`expected_loss` はその回答履歴を得た後、現在の水位の分布から見積もった損失である。入力例の実際の損失は $\lvert83-80\rvert=3$ 点。実際の損失と、まだ真の水位を知らない段階の見積もりは別の値である。

1. `cdf[x]` は水位が `x` 未満である確率。例えば `cdf[32]` は `weights()[0]` から `weights()[31]` までの和である。センサーが「いいえ」を返す確率には測定誤差も入るので、両者は一致するとは限らない。
2. `pool` に残す上限は `width` 個。`std::ranges::min_element` で未使用の境界から目標に最も近いものを探す。候補の重複を消して1個しか残らなければ、全候補の1問版で選んだ質問をそのまま使う。
3. `r.best->index` は `pool` の中の位置。`pool` から取り出した境界値を `observe` に渡す。ここでは境界が一意なので元の列から同じ値を消せる。同じ質問値に複数の使用枠がある問題では、元の位置や一意のIDを一緒に持つ。
4. 使った境界だけを除き、次回は重みから `pool` を作り直す。今回の計画は、次回に追加される候補を知らない。このため、絞った候補での評価値を、8問全体で得られる改善量とは解釈できない。

上限を2候補にして深さ2で両方を使う計画では、質問する順序で評価値が変わらない。回答ごとに異なる2問目を選びたいときは、3候補以上を残す。

この方法では全候補の1問評価が毎回必要になる。そこも重ければ、例35のように質問の種類を使って最初に減らせるか検討する。質問が有料なら `select_for_decision` と `select_for_decision_plan` に同じ `cost` を渡し、実際に使った質問の費用を別に記録する。

#### 8問を終えたときの損失と時間

例34の条件で、最初から最後まで同じ選び方を繰り返す方法と、途中で切り替える方法を比べた。どの行も質問を8回行い、最後に同じ `decide` を使って設定値を選ぶ。損失も時間も小さい方がよい。

| 質問の選び方 | 8問後の平均損失（点） | 8回分の選択時間（ms） |
|---|---:|---:|
| 損失で毎回1問先、全候補 | 10.713 | 0.73 |
| 情報量で毎回1問先、全候補 | 10.085 | 1.41 |
| 情報量で最大2問先、`select_screened_plan` | 10.057 | 0.89 |
| 損失で1問ずつ、残り2問から全候補の損失を先読み | 9.858 | 15.24 |
| 情報量で1問ずつ、残り2問から全候補の損失を先読み | 9.549 | 15.93 |
| 損失で最大2問先、最大4候補 | 9.816 | 0.88 |
| 損失で最大2問先、最大8候補 | 9.333 | 1.21 |
| 損失で最大2問先、最大16候補 | 9.273 | 2.49 |
| 損失で最大3問先、最大8候補 | 9.373 | 4.72 |
| 損失で最大2問先、全候補 | 9.215 | 112.00 |

- **最初に試すなら**、この問題では最大8候補で2問先を読む方法が使いやすい。全候補で損失を基準に1問ずつ選ぶ場合と比べて、8回分で約0.49 msの追加で平均損失が約1.38点下がった。さらに時間を使える場合は、8候補のまま3問に深くするより、16候補に広げて2問のままにした方が、時間も損失も小さかった。
- **深く読んでも、8問後の成績は必ずしも上がらない。** 最大8候補で2問先を読むと最初は境界64、3問先なら48を選んだ。どちらも評価した範囲より先の損失は見ていない。実回答で候補も作り直すため、今回の計画で見込んだ次の質問をそのまま使うとも限らない。
- **目的を切り替える案も比較する。** 序盤の1問ずつでは、最終行動が変わらない質問が同点になりやすい。初めの6回で水位全体を絞る案は、この条件では行動の損失で1問ずつ選ぶ案より良かった。目的に関係の薄い情報が多い問題では逆になり得る。

**測り方。** 真の水位128通りと、8回の回答が正しいか逆かの $2^8=256$ 通りを、発生確率で重み付けした。例えば8回のうち1回だけ誤る特定の並びは、全て正しい並びの7分の1の確率で起きる。プログラムは同じ回答履歴をまとめ、各枝で次の質問を選び直す。全ての水位と誤りの組に対して、最後の設定値の損失を整数で集計した。`select_screened_plan` は標本予算32、残す候補数8、最大2問、乱数の種42で、乱数の選び方を固定した値である。

時間は**実際に1回の問題で通る8回分の選択時間の期待値**。各履歴で質問を選ぶ時間を測り、その履歴が生じる確率を掛けて合計した。候補を作る時間も含む。全履歴を検証するためのコピー、`observe`、使用済み候補の削除、`decide`、入出力は含めない。Linux、AMD EPYC 7763、GCC 14.2、C++20、`-O2`、単一スレッド、期限なしで5回実行し、時間は中央値を示した。時間の上限を保証する値ではない。例えば選択に合計3 ms使えるなら、この表では16候補で2問先まで読む案が試す候補になる。実戦では別の入力でも測り、長くかかった回を確認してから使おう。

比較用の `examples/policy_comparison.cpp` と測定結果はサンプル一式に含まれる。ヘッダのある場所で `g++ -std=c++20 -O2 -I. examples/policy_comparison.cpp -o compare` を実行し、続けて `./compare` を実行すると、水位の比較が標準出力に、[ガイドの引き出しの比較](./active_query_selector_step_by_step_v18.md#1問先の正答率が同点になる例)が標準エラー出力に出る。

### 35 種類ごとに代表を残してランプを読む

8個のランプの点灯状態を12回の測定で当てる。各ランプを測る機器が16台ずつ、合計128台ある。各機器は1回だけ使え、同じランプを別の機器で読み直すことはできる。どの機器も独立に読み間違える。

1問先で全128台を採点しなくても、同じランプを調べるなら、同じ費用で読み間違いの少ない機器を優先できる。そこで毎回、各ランプの未使用の中で最も正確な1台、合計最大8台を残し、`select_for_accuracy_plan` で2問先まで読む。

**入力形式**　1行目は実演用の真の点灯状態を表す0〜255の整数。ランプ番号は0〜7で、点灯しているランプ $j$ について $2^j$ を足した値を使う。例えば番号0と2だけが点灯なら $1+4=5$。2行目は測定順に誤りの有無を12個並べる。0は正しく、1は逆に答える。

**入力例**

```text
173
0 0 0 0 0 0 0 0 0 0 0 0
```

**コード**

```cpp
#include "active_query_selector_v18.hpp"  // 質問を種類ごとにまとめ、代表だけで正答率を先読みする。
#include <algorithm>
#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    using Size = std::size_t;
    Size truth;
    std::array<Size, 12> flips{};
    if (!(std::cin >> truth) || truth >= 256) return 1;
    for (Size& f : flips) if (!(std::cin >> f) || f > 1) return 1;

    // 機器番号は「ランプ番号 × 16 ＋ そのランプの中での順位」。順位0が最も正確。
    auto lit = [](Size h, Size lamp) { return (h >> lamp) & 1U; };
    auto predict = [&](Size h, Size id) {
        const double correct = double(60 - id % 16) / 64;  // この機器が正しい値を返す確率。
        return lit(h, id / 16) ? correct : 1 - correct;  // ライブラリには回答1の確率を返す。
    };
    auto label = [](Size h) { return h; };  // 8灯すべての状態を一つの番号として当てる。
    ActiveQuerySelector s(256, 2, predict);  // 256状態を等確率とし、回答は0と1。
    std::array<Size, 8> used{};  // 各ランプで、精度順に何台使ったかを呼び出し側で覚える。

    for (Size t = 0; t < flips.size(); ++t) {
        std::vector<Size> pool;
        for (Size lamp = 0; lamp < 8; ++lamp) {
            if (used[lamp] < 16) pool.push_back(16 * lamp + used[lamp]);  // 各種類から未使用の先頭1台。
        }
        if (pool.empty()) break;
        const Size depth = std::min({Size{2}, flips.size() - t, pool.size()});  // 実行するのは毎回1問。
        const auto r = s.select_for_accuracy_plan(pool, label, depth);  // 今の代表の組み合わせを比較する。
        if (!r.best) return 1;  // 位置が得られたか確認する。
        const Size id = pool[r.best->index];  // 代表の中の位置を機器番号に戻す。
        const Size lamp = id / 16;
        const Size y = lit(truth, lamp) ^ flips[t];  // 模擬回答。実機では id を指定して読み取る。
        std::cout << id << (t + 1 == flips.size() ? '\n' : ' ');
        if (!s.observe(id, y)) return 1;  // 実際に選んだ機器の精度で重みを更新する。
        ++used[lamp];  // 次回はこのランプについても次の機器を候補にできる。
    }
    std::cout << "guess=" << s.most_likely_label(label) << '\n';  // 最後の重みで全体の状態を答える。
}
```

**出力例**

```text
0 16 32 48 64 80 96 1 17 2 3 112
guess=173
```

**出力の読み方**　1行目は使った機器番号の列。番号0はランプ0の1台目、16はランプ1の1台目、1はランプ0の2台目を指す。`guess` は最終回答の点灯状態である。各ランプで正しい値を返す確率は1台目が $60/64$、2台目が $59/64$ と下がり、16台目は $45/64$。同点や小さな丸めの差によって質問順が変わることがある。

**何が省略されたか。** 同じランプの機器は、今回の計画には1台だけ入る。実測の後には同じランプを再測定できるが、先読み中には「最初の答えが意外だったらすぐ同じランプを測り直す」という計画が入らない。再測定が効くなら、種類ごとに2台残す案も比べよう。異なるランプを調べても同じ故障原因で一緒に誤る場合は、独立な誤りの仮定を見直す。
