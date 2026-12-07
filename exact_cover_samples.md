# ExactCover サンプルコード集

**対象ヘッダ**　`exact_cover_v09.hpp` ／ **実行環境**　C++20・GCC

「何を一度ずつ決めるのか」「同じものを二度使ってはいけないのはどこか」。この二つを見分けて、手元の問題を候補の表に変えるためのサンプル集です。第1章では小さな表を手で読み、第2章ではAPIを引き、第3章では24種類の問題を独立したプログラムで試せます。

## 1. 何を解くライブラリか？

### 1.1 一括で頼める仕事をどう分けるか

文化祭の受付・案内・清掃を、それぞれちょうど1回ずつ誰かに担当してほしいとします。班から届いた申し出は次の4件です。機材は1台だけあり、二つの班に同時には貸せません。得点は、主催者がその申し出をどれだけ歓迎するかを示します。

| 行ID | 申し出 | 受付 | 案内 | 清掃 | 機材 | 得点 |
|---|---|---:|---:|---:|---:|---:|
| 0 | 青班が受付と案内を担当 | 1 | 1 | 0 | 1 | 7 |
| 1 | 緑班が清掃を担当 | 0 | 0 | 1 | 0 | 3 |
| 2 | 赤班が受付を担当 | 1 | 0 | 0 | 0 | 4 |
| 3 | 白班が案内と清掃を担当 | 0 | 1 | 1 | 1 | 8 |

**行**は、まとめて採用するか、見送るかを決める一つの候補です。行0を選べば、受付と案内の両方を青班に頼み、機材も貸します。受付だけを頼むなら、その申し出を別の行として用意します。

**列**は、採用した行の中で何回使うかを決める条件です。表の1はその条件を使うこと、0は使わないことを表します。列ごとに、採用した行の1を縦に足してください。

- **必須列**は合計がちょうど1です。受付・案内・清掃は、どれも担当が必要で、二重に頼むこともできません。
- **任意列**は合計が0か1です。機材を使う班はなくてもよく、使うなら1班までです。「任意」でも同じ機材の取り合いは許されません。

行0と1を選ぶと3つの仕事がちょうど1回ずつ埋まり、合計は10点です。行2と3も条件を満たし、合計は12点です。行0と3なら15点ですが、案内も機材も重なるため失格です。こうして**すべての必須列をちょうど1回ずつ覆い、任意列も重ねない行の組**を、このライブラリでは完全被覆（Exact Cover）の解と呼びます。条件を満たす解は「実行可能解」とも呼びます。

### 1.2 どの数を大きくしたいか

得点付きの問題で、比べたい数字を計算する式を**目的関数**といいます。このライブラリが最大にするのは、選んだ行の得点の合計です。

$$\max_ {x} S(x), \qquad S(x)=\sum_ {i=0}^{m-1} w_ {i} x_ {i}$$

| 記号 | 意味 | 上の表で行2と3を選ぶ場合 |
|---|---|---|
| $m$ | 登録した候補の総数 | 4 |
| $i$ | 候補を区別する行ID。0から $m-1$ まで | 0、1、2、3 |
| $w_ {i}$ | 行 $i$ に与えた得点。負や0も可 | 順に7、3、4、8 |
| $x_ {i}$ | 行 $i$ を採用すれば1、見送れば0になる数。これが決めたい値 | 順に0、0、1、1 |
| $x$ | すべての採否を行ID順に並べたもの | $(0,0,1,1)$ |
| $S(x)$ | その選び方の合計点 | $7\times0+3\times0+4\times1+8\times1=12$ |

$\sum$ は指定範囲の足し算です。掛け算の相手が0ならその行の点は消え、1ならそのまま残ります。$\max$ は、条件を満たす $x$ の中で $S(x)$ が最大になるものを求める、という指示です。得点は入力で決めておき、選ぶ行の組を変えます。

### 1.3 選んでよい組み合わせ

列の番号を $j$、その列が1になっている行IDの集まりを $R_ {j}$ とします。$i\in R_ {j}$ は「行 $i$ が列 $j$ を使う」という意味です。その列を使う行だけに絞って採否を足せば、使った回数がわかります。

**必須列ごとの条件**

$$\sum_ {i\in R_ {j}} x_ {i}=1$$

**任意列ごとの条件**

$$\sum_ {i\in R_ {j}} x_ {i}\leq 1$$

たとえば受付の条件は $x_ {0}+x_ {2}=1$、機材の条件は $x_ {0}+x_ {3}\leq 1$ です。担当者がいない必須の仕事が一つでもあれば解はありません。採用できる案がすべて赤字なら、最大点も負になることがあります。

得点を使わずに、条件を満たす組を一つ求める、全部見る、件数を調べることもできます。費用を最小にしたければ、各行の得点を費用のマイナスにします。費用11円と14円なら、得点はそれぞれ−11と−14なので、最大なのは11円の案です。

## 2. APIリファレンス

### 2.1 何を呼べばよいか

`#include "exact_cover_v09.hpp"` でグローバルなクラス `ExactCover` を使えます。以下では候補表を `p`、問い合わせの設定を `opt` と書きます。「問い合わせ」は、登録した表を使って答えを求める1回の呼び出しを指します。

| 知りたいこと | 呼び出し | 戻り値の型 | 使用例 |
|---|---|---|---|
| 条件を満たす案が一つほしい | `p.find_one()` | `ExactCover::Result` | 01、13、17 |
| 合計点の最大値とその案がほしい | `p.maximize()` | `ExactCover::Result` | 02～08、20、22～24 |
| 解ごとに独自の判定や集計をしたい | `p.enumerate(visit)` | `ExactCover::Stop` | 10、12、18～20 |
| 解が何件あるか、ある件数まで知りたい | `p.count_up_to(limit)` | `ExactCover::CountResult` | 11、13 |

以下では宣言を読みやすくするため、整数の得点型を `std::int64_t`、ID列の型を `std::span<const int>` と具体的な型名で表します。`Options` などの公開型はクラスの内側にあるため、利用時は `ExactCover::Options` のように書きます。`std::span` は連続したデータをコピーせずに参照する型です。

### 2.2 候補表を作る

**`explicit ExactCover(int primary_count, int secondary_count = 0)`**

| 引数 | 指定できる値 | 省略時 | 意味 |
|---|---|---|---|
| `primary_count` | 0以上の `int` | 必須 | 必須列の個数。以下では `P` |
| `secondary_count` | 0以上の `int` | `0` | 任意列の個数。以下では `Q` |

行がまだない候補表を作るコンストラクタです。戻り値はありません。列数は構築時に決まります。`P = 0` のときは登録できる行がなく、何も選ばない空の解が1通りあります。`P > 0` でどの候補にも入っていない必須列があれば解は0通りです。

**`void reserve(int row_count, int entry_count)`**

| 引数 | 指定できる値 | 省略時 | 意味 |
|---|---|---|---|
| `row_count` | 0以上の `int` | 必須 | 予定する表全体の行数 |
| `entry_count` | 0以上の `int` | 必須 | 全行に書く列IDの個数の合計。必須列と任意列を両方含む |

登録用のメモリを先に確保します。戻り値はありません。3個ずつ列IDを持つ行を100行作るなら `p.reserve(100, 300)` です。呼び出しは任意で、見積もりを超えても行を追加できます。予約だけでは行は増えません。

### 2.3 候補を登録する、得点を変える

**`add_row` の2形式**　列すべてに一続きの番号を振ります。

- `int add_row(std::span<const int> columns, std::int64_t score = 0)`
- `int add_row(std::initializer_list<int> columns, std::int64_t score = 0)`

`columns` は必須の引数です。必須列が `0` から `P-1`、任意列が `P` から `P+Q-1` です。`std::vector<int>` や `std::array<int, N>` を渡す場合は最初の形式、`{0, 2, 4}` と直接書く場合は後の形式が使えます。列IDの順番は自由です。

**`add_row_with_resources`**　必須列と任意列に、それぞれ0から番号を振ります。

`template<class P = std::initializer_list<int>, class S = std::initializer_list<int>> int add_row_with_resources(const P& primary, const S& resources, std::int64_t score = 0)`

この宣言の `P` と `S` は引数の**型**を表すテンプレート引数です。通常は自動で決まり、列の個数を指定する必要はありません。`primary` と `resources` はそれぞれ `std::span<const int>` にできる連続した整数列か、波括弧のリストです。互いに異なる形式を組み合わせられます。

| 引数 | 取り得る値 | 省略時 |
|---|---|---|
| `primary` | 0から必須列数−1までの番号を1個以上 | 必須 |
| `resources` | 0から任意列数−1までの番号を0個以上 | 必須。使わない場合は `{}` を渡す |
| `score`（両メソッド共通） | 符号付き64ビット整数。正・0・負を使用可 | `0` |

たとえば `ExactCover p(3, 2)` で、必須列0と2、および2番目の任意列を使う7点の案は、次の**どちらか一方**で登録します。

| 番号の付け方 | 同じ候補を表す呼び出し | 任意列の指定 |
|---|---|---|
| 通し番号 | `p.add_row({0, 2, 4}, 7)` | 必須列3個の後にあるので `3 + 1 = 4` |
| 種類別の番号 | `p.add_row_with_resources({0, 2}, {1}, 7)` | 任意列の中で0から数えて `1` |

いずれも戻り値は追加した行のID（`int`）です。0から登録順に増え、行を追加しても既存の番号は変わりません。登録用の配列はメソッドから戻った後に変更・破棄できます。

- 1行には少なくとも一つの必須列が必要です。任意列だけの行は作れません。選ぶかどうか自体が自由な企画は、例08のように実施と見送りのどちらかを決める必須列を作れます。
- 1行の中で同じ列を2回指定できません。種類別の指定では必須列0と任意列0は別物です。
- 同じ列と得点の候補を2回登録すると、異なる行IDが付きます。列挙と計数では、どちらを選んだかで別の解になります。1組の行を選ぶ順番だけで件数が増えることはありません。

**`void set_score(int row, std::int64_t score)`**

`row` は登録済みの行ID、`score` は置き換え後の得点です。両方とも必須で、戻り値はありません。7点の行を9点にするなら、新しい値の9を渡します。この変更と行の追加は、次の問い合わせにも残ります。ある行の中身を差し替えたいときは、新しい行を登録し、以後の問い合わせで古い行を禁止する方法があります。

### 2.4 その回の条件を決める `ExactCover::Options`

`ExactCover::Options opt;` と宣言して、必要な項目だけ設定します。全メソッドに共通の設定ですが、`hint_rows` が有効なのは `find_one` と `maximize` です。

| 公開メンバー | 型 | 既定値 | 設定できる値と意味 |
|---|---|---|---|
| `time_limit_us` | `std::int64_t` | `-1` | −1は相対制限なし。0はすぐに終了。正なら呼び出し開始からのマイクロ秒数。−2以下は不可 |
| `deadline` | `std::chrono::steady_clock::time_point` | 同型の `max()` | この時計上での終了希望時刻。既定値は期限なし。すでに過ぎていれば即時終了 |
| `required_rows` | `std::span<const int>` | 空 | 今回必ず選ぶ行IDの一覧 |
| `forbidden_rows` | `std::span<const int>` | 空 | 今回選んではいけない行IDの一覧 |
| `hint_rows` | `std::span<const int>` | 空 | できれば参考にしてほしい行IDの一覧。採用義務も加点もない |

**行IDの渡し方**　3項目とも有効な登録済みの行IDだけを使い、各リスト内の重複は避けます。たとえば `std::vector<int> fixed{2, 5};` を作り、`opt.required_rows = fixed;` とします。`opt` は配列を借りるので、問い合わせが終わるまで配列を破棄したり、要素の追加などで保存場所を変えたりしないでください。`Options` をコピーしても配列は共有されます。同じ設定を再利用する場合は、次回も参照先が有効か確認します。

**固定と禁止**　同じ行を固定かつ禁止した場合や、固定した2行が同じ列を使う場合は、両立できないため解がありません。条件はその問い合わせにだけ適用されます。続けて `p.find_one()` と呼べば、固定も禁止もない状態で解けます。同じ `opt` をもう一度渡せば同じ条件が再度適用されます。

**ヒント**　前の解の行IDを渡すと、現在の固定・禁止条件を含めて検査されます。完全な合法解なら、`find_one` はそれを返せます。`maximize` は今の得点で評価し、より高い点を目指します。不完全なヒントや条件変更で使えなくなった組は、選び方の参考にとどまります。無効な行IDやリスト内の重複は渡せません。`enumerate` と `count_up_to` はヒントを使いません。

**時間の単位**　1ミリ秒は1000マイクロ秒です。`time_limit_us = 48000` は約48ミリ秒で、表を作る時間は含みません。表の作成も含めたいときは、その前に `deadline` を設定します。両方指定すると早く来る方が有効です。期限は目安です。時間確認の間隔、訪問者の実行、表の復元、出力の時間を見込んで余裕を取ります。期限が早すぎると完全なヒントを確認する前に戻る場合もあります。

### 2.5 解を求める4種類のメソッド

宣言中の `o` は設定を読み取る `const Options&` です。下では、引数を省いたときに既定設定が使われることを `= {}` と略記します。乱数付きの形式では `o` を省略できません。既定設定で乱数だけ使うなら `p.find_one({}, rng)` のように書きます。

| 呼び出し形式 | 戻り値 | 何が得られるか |
|---|---|---|
| `find_one(const Options& o = {})` | `Result` | 最初に得た実行可能解を一つ。最高点の保証はない |
| `find_one(const Options& o, G& rng)` | `Result` | 指定した乱数生成器を使って実行可能解を一つ探す |
| `maximize(const Options& o = {})` | `Result` | 見つかった中で合計点が最も高い解を一つ。完了時は最適 |
| `maximize(const Options& o, G& rng)` | `Result` | 指定した乱数生成器を使って合計点を最大化する |
| `enumerate(Visitor&& visitor, const Options& o = {})` | `Stop` | 見つけた解ごとに `visitor` を呼び、最後に停止理由を返す |
| `count_up_to(int limit, const Options& o = {})` | `CountResult` | 指定件数までの数と停止理由。解の行IDは保持しない |

**乱数生成器 `rng`**　`G` はC++20の `std::uniform_random_bit_generator` を満たす型です。たとえば `std::mt19937 rng(42);` のように変数を作り、変更できる参照として渡します。生成器の状態は進むことがあります。乱数は探索の選択に使われ、全解が等確率で選ばれる保証はありません。乱数を渡さない形式にシードの指定はありません。列挙と計数には乱数付きの形式がありません。

**訪問者 `visitor`**　解が見つかるたびに呼ばれる、利用者が用意する関数です。省略できません。ラムダ式などで `bool visit(std::span<const int> rows, std::int64_t score)` の形に対応させます。

| 訪問者との受け渡し | 意味 |
|---|---|
| 第1引数 `rows` | 固定分も含めて選んだ行IDの一覧。その呼び出しの中だけ有効。残したい場合は `std::vector<int> copy(rows.begin(), rows.end());` のように内容をコピーする |
| 第2引数 `score` | その解の合計点。得点を一切指定していなければ0 |
| 戻り値 `true` | 次の解も受け取る。全件処理するなら毎回これを返す |
| 戻り値 `false` | 今の解で列挙を終了する。停止理由は `visitor_stop` |

訪問者は解が0件なら一度も呼ばれません。標準の得点以外の条件を使いたいときは、例18のように不合格なら `true` で次へ進みます。`false` はその解を除外するだけでなく、列挙全体を止める指示です。訪問中は同じ候補表への再問い合わせ、行追加、得点変更、例外の送出をしないでください。

**上限 `limit`**　1以上の `int` で、必須の引数です。1なら存在確認、2なら一意性の判定に使えます。上限を超えて数え続ける指定はありません。`count_up_to` と `enumerate` はどちらも条件に合うすべての得点の解を対象にします。最高点と同点の解だけが必要なら例20を参照してください。

### 2.6 結果の型と、停止理由の読み方

次の3型は結果を格納する公開構造体です。通常はメソッドの戻り値を `auto` で受け取ります。表の「初期値」は、型の宣言に書かれているメンバー初期値、またはコンテナの既定の状態です。初期値の指定がない数値や列挙型は、変数を自分で宣言するだけで値が決まるとは限りません。

| 型 | メンバーと型 | 初期値 | 戻り値としての意味 |
|---|---|---|---|
| `Solution` | `rows` · `std::vector<int>` | 空 | 採用行のID。固定行を含む。昇順とは限らない。解自身が配列を所有する |
| `Solution` | `score` · `std::int64_t` | 指定なし | 取得時点の採用行の合計点。空の解なら0 |
| `Result` | `stop` · `Stop` | `Stop::exhausted` | 問い合わせが終わった理由 |
| `Result` | `best` · `std::optional<Solution>` | 解なし | 解を取得したときだけ `Solution` を持つ。`find_one` では最初の解、`maximize` では取得済みの最高点の解 |
| `CountResult` | `count` · `int` | 指定なし | 確認できた解の件数。0から指定上限まで |
| `CountResult` | `stop` · `Stop` | 指定なし | 計数が終わった理由 |

`if (ans.best)` で解があることを確認してから、`ans.best->score` や `ans.best->rows` を読みます。空の解でも `best` には値があります。`rows.empty()` や点数の正負では解の有無を判断できません。取得済みの `Solution` は、候補表を再利用したり `set_score` で点を変更したりしても書き換わりません。

**`enum class ExactCover::Stop` の全5値**　コードでは `ExactCover::Stop::time_limit` のように比較します。

| 値 | 返すメソッド | 何を断定できるか |
|---|---|---|
| `first_solution` | `find_one` | 条件に合う1解を取得した。唯一性も最適性も判定していない |
| `exhausted` | 全4種類 | 必要な確認が完了した。`find_one` なら解なし。`maximize` なら `best` があれば最適、なければ解なし。`enumerate` なら全件を訪問済み。`count_up_to` なら `count` が正確な総数 |
| `time_limit` | 全4種類 | 期限で中断。`best` があれば合法な案として使える。未取得でも解なしとはいえない。計数や訪問済みの件数は総数の下限 |
| `visitor_stop` | `enumerate` | 訪問者が `false` を返した。ここまでに訪問した解は有効。続きの有無は未確認 |
| `limit_reached` | `count_up_to` | `count == limit`。少なくともその件数がある。ちょうど上限件の場合にもこの値が返る |

たとえば `count_up_to(2)` で1件だけ見つかって `exhausted` なら唯一解です。1件で `time_limit` なら2件目があるかは未確定です。2件で `limit_reached` なら、正確な総数がわからなくても唯一解でないことは確定します。

### 2.7 デバッグ表示と利用範囲

すべての出力演算子の第1引数は `std::ostream& os`、戻り値は同じ `std::ostream&` です。両引数とも必須です。`std::cerr << ans << '\n';` のように使えます。表は表示例で、演算子自身は末尾に改行を付けません。

| 第2引数 | 表示例 | 掲載例 |
|---|---|---|
| `ExactCover::Stop stop` | `visitor_stop` | 18 |
| `const ExactCover::Solution& s` | `score=8, rows=[1, 2]` | 24 |
| `const ExactCover::Result& result` | `stop=exhausted, best={score=9, rows=[0, 1]}` または `stop=time_limit, best=none` | 23 |
| `const ExactCover::CountResult& result` | `stop=limit_reached, count=3` | 11 |

`Solution` と `Result` の行IDは先頭20件まで表示されます。21件以上では末尾に `...] (21 total)` のように総数が付きます。正式な解の出力には `rows` を直接使います。

- 行数、列数、全行の所属数（列IDの延べ個数）とその合計が、管理用の添字も含めて `int` に収まる大きさで使います。全行の得点の絶対値の合計は `std::int64_t` に収めます。
- シングルスレッドでの使用を想定しています。入力条件を守ってください。誤ったIDなどは `assert` の対象で、入力エラーを示す戻り値はありません。
- 解の数が多いと、全列挙は出力だけでも長時間かかります。必要なのが1解か、最適解か、件数の下限かを先に決めます。再帰の深さは必須列数以下ですが、大きな表ではスタック使用量にも注意してください。

## 3. ユースケース

### 使い方

例ごとに独立した `main` 関数があります。使いたい例のC++ブロックを一つだけコピーし、`exact_cover_v09.hpp` と同じフォルダーに保存してください。たとえば例01を `01_shifts.cpp`、標準入力例を `01_shifts.in` として保存したら、次の2行で試せます。

```sh
g++ -std=c++20 -O2 01_shifts.cpp -o sample
./sample < 01_shifts.in
```

配布用のZIPには、各例の `.cpp`、入力例の `.in`、標準出力例の `.out` が入っています。診断がある例だけ標準エラー出力例の `.err` もあります。ターミナルで両方が混ざって見える場合は、実行時に `2> debug.txt` を付けると診断を別ファイルに分けられます。

**入力と出力の共通ルール**

- 入力は空白または改行で区切ります。`ID…` は、直前に示した個数だけ番号を並べる意味です。入力例の通りの形式で、範囲内の値を与えてください。
- 例16のスイッチ番号と数独の記号など、明記したものを除き、ID・行・列・時刻はすべて0始まりです。盤面の左上が行0・列0で、下へ行、右へ列が増えます。
- 人数・盤面の寸法など問題自体の大きさは正、候補や制約の件数は0以上、1候補がまとめて引き受ける項目は1個以上で重複なしとします。各例で指定した例外を優先します。
- 点数などは整数です。個別の入力値や番号の計算は各例の変数の型に収め、合計点や全列挙での集計は符号付き64ビット整数に収めてください。入力の妥当性を検査するコードは省いています。
- 複数の正解がある問題では、出力例はそのうちの一つです。列挙順、同点時の採用行、デバッグ表示の行順は固定されません。例24では持ち時間や実行環境も結果に影響します。

### 目的から選ぶ早見表

| 例 | 解きたい問題 | 使いどころ |
|---|---|---|
| 01 | 文化祭の担当を、抜けも重複もなく決める | 一つの候補で複数の仕事を引き受ける |
| 02 | 配送ルートの組み合わせで総費用を最小化する | 負の得点と共用資源 |
| 03 | 生徒・指導員・テーマを一組ずつ決める | 三つの集合を同時に対応付ける |
| 04 | 定員が異なる教室に参加者を割り当てる | 容量を複数の座席に分ける |
| 05 | 全員をちょうどK班に分ける | 必要な班の数だけ必須の枠を作る |
| 06 | 授業の開始時刻と教室を決める | 時間の重なりを複数の資源で防ぐ |
| 07 | 出展者の長方形ブースを重ならないように配置する | 候補の長方形を、使用するマスの一覧に変換する |
| 08 | 両立しない企画を避けて採否を決める | 見送り行と、競合する二者専用の列 |
| 09 | 隣り合う地区を塗り分ける | 色ごとの競合、指定色、乱数を使った解の取得 |
| 10 | 文字列を辞書の単語に分ける全パターンを表示する | 連続区間を行に変換して全解を列挙 |
| 11 | 穴のある床をドミノで埋める方法を上限まで数える | 同じ形の駒を区別せずに計数 |
| 12 | 置けないマスを避けてクイーンの配置を集計する | 斜めの競合と、解を保存しない集計 |
| 13 | 数独の解が一つだけか判定し、完成盤を出す | 既知の数字を固定し、解を数えてから一つ取得する |
| 14 | 番号の付いた長方形を回転させ、全枚数を使い切る | マスだけでなく、実物のピースも必須列にする |
| 15 | 縦と横のヒントから白黒の絵を復元する | 互いに矛盾する二つの選択を任意列で結び付ける |
| 16 | 各ルールを一つ以上の条件で満たすスイッチ設定を探す | 成立の根拠を一つ選び、論理和を表す |
| 17 | 休みの希望を守って総当たり戦を組む | 対戦カードを自動生成し、休みの日を候補から除く |
| 18 | 全都市を一周できる予算内の経路を探す | 解を追加条件で検査し、合格したら列挙を止める |
| 19 | 最も低い満足度をできるだけ高くする | 合計以外の評価基準と同点時の優先順位 |
| 20 | 最高点になるペア分けが何通りあるか調べる | 最適値の取得と、その値に一致する解の集計 |
| 21 | どの説明にも必ず登場する原因を特定する | 候補を一つずつ禁止して必要性を証明する |
| 22 | 閉鎖や予約を反映し、移動する人を最少にする | 守るべき制約と、できれば満たしたい希望を分ける |
| 23 | 見積もりの更新・新規提案・一時停止に対応する | 同じ候補表で得点変更と行追加を続け、前の解を渡す |
| 24 | 時間内にロボット全台の次の一手を決める | 絶対期限、相対時間、乱数、初期案、時間切れ時の代案 |

### 仕事の分担と割当

#### 01　文化祭の担当を、抜けも重複もなく決める

受付・案内・清掃の分担を決めます。各班は申し込んだ仕事をまとめて担当します。「受付と案内」の班に、受付だけを頼むことはできません。各仕事をちょうど1班に任せられるかを調べます。

**候補表の作り方**　仕事を必須列、班からの申し出を1行にします。班ごとに候補は一つです。登録時に返った行IDと班名を対応させ、答えを元の名前に戻します。

**入力**　`N M` は仕事数と班数。続いて班名、仕事数 `K`、異なる `K` 個の仕事IDの順で `M` 行。班名には空白を含めません。

**出力**　採用した班名を入力順に1行ずつ。全仕事を分担できなければ `NO`。

**`01_shifts.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m;
    cin >> n >> m;

    ExactCover p(n);  // n個の仕事はすべて必須。仕事IDは0からn-1
    vector<string> name(m);
    for (int i = 0; i < m; ++i) {
        string team;
        int k;
        cin >> team >> k;
        vector<int> jobs(k);
        for (int& j : jobs) cin >> j;

        int id = p.add_row(jobs);  // 一覧の仕事をすべて引き受ける1候補。得点は既定の0
        name[id] = team;           // add_rowの戻り値は候補の行ID
    }

    auto ans = p.find_one();  // 時間制限なしで実行可能な組み合わせを一つ探す
    if (!ans.best) {           // 無制限なので、未取得なら解なし
        cout << "NO\n";
        return 0;
    }

    auto ids = ans.best->rows;  // 返るのは仕事IDではなく採用された行ID
    ranges::sort(ids);
    for (int id : ids) cout << name[id] << '\n';
}
```

**標準入力例**

```text
3 3
Blue 2 0 1
Red 1 1
Green 1 2
```

**標準出力例**

```text
Blue
Green
```

**例の読み方**　仕事0・1を青班、仕事2を緑班が担当します。班名の表示順は、解を見つけた順に依存しないように並べ直しています。

#### 02　配送ルートの組み合わせで総費用を最小化する

運転手ごとに、あらかじめ所要時間を確認した配送ルートがあります。各荷物は1回だけ届け、各運転手が走るのは高々1ルートです。候補にあるルートだけを使って費用を最小にします。

**候補表の作り方**　荷物が必須列、運転手が任意列です。ルート全体を1行にして、費用の符号を反転します。距離や訪問順は入力のルートを作る段階で決めておきます。

**入力**　`N D M` は荷物数、運転手数、候補数。続く `M` 行は `運転手ID 費用 K 荷物ID…`。費用は非負、各ルートの荷物は異なる `K` 個です。

**出力**　最小費用、次の行にルートIDを昇順で出力。運べなければ `NO`。

**`02_routes.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, drivers, m;
    cin >> n >> drivers >> m;

    ExactCover p(n, drivers);  // 荷物は各1回、運転手は各0回か1回
    for (int i = 0; i < m; ++i) {
        int driver, k;
        int64_t cost;
        cin >> driver >> cost >> k;
        vector<int> parcels(k);
        for (int& x : parcels) cin >> x;

        p.add_row_with_resources(parcels, {driver}, -cost);  // 運転手は0始まりの任意列。負の費用を得点にする
    }

    auto ans = p.maximize();  // 得点最大が費用最小。ここでは最後まで解く
    if (!ans.best) {           // 全荷物を運べる組み合わせがない
        cout << "NO\n";
        return 0;
    }

    cout << -ans.best->score << '\n';  // 出力時に費用の符号を戻す
    auto ids = ans.best->rows;         // 入力と同じ順に登録したので行IDがルートID
    ranges::sort(ids);
    for (size_t i = 0; i < ids.size(); ++i) {
        if (i) cout << ' ';
        cout << ids[i];
    }
    cout << '\n';
}
```

**標準入力例**

```text
3 2 4
0 7 2 0 1
0 2 1 2
1 4 1 2
1 12 2 0 1
```

**標準出力例**

```text
11
0 2
```

**例の読み方**　ルート0と1は合計9円ですが、両方とも運転手0が必要です。ルート0と2なら運転手が別で、合計11円です。

#### 03　生徒・指導員・テーマを一組ずつ決める

生徒、指導員、研究テーマがそれぞれ同じ数だけあります。指導可能な三つ組だけが候補です。全員と全テーマを1回ずつ使い、希望点の合計を最大にします。

**候補表の作り方**　3種類とも必須列です。同じ0番でも、生徒0、指導員0、テーマ0は別の条件です。番号の範囲を `N` 個ずつずらします。

**入力**　先頭に `N M`。生徒は `N` 人、指導員も `N` 人、テーマは `N` 件で、候補は `M` 件です。続いて `生徒ID 指導員ID テーマID 希望点` を `M` 行。各種類のIDは0から `N-1`。

**出力**　最大合計点の後に、生徒ID順に `生徒ID 指導員ID テーマID`。組めなければ `NO`。

**`03_triples.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m;
    cin >> n >> m;

    ExactCover p(3 * n);  // 生徒、指導員、テーマにn列ずつ割り当てる
    p.reserve(m, 3 * m);  // m行を登録し、各行には3個ずつ列IDを書く
    vector<array<int, 3>> triple(m);
    for (auto& [s, t, k] : triple) {
        int score;
        cin >> s >> t >> k >> score;
        p.add_row({s, n + t, 2 * n + k}, score);  // 3種類のIDの範囲を分離し、組全体の点を登録
    }

    const auto ans = p.maximize();  // 全体の合計が最大になる三つ組を選ぶ
    if (!ans.best) {                // 一人でも取り残す組み合わせは解にならない
        cout << "NO\n";
        return 0;
    }

    vector<array<int, 3>> selected;
    for (int id : ans.best->rows) {  // 登録した行IDで元の三つ組に戻す
        selected.push_back(triple[id]);
    }
    ranges::sort(selected);
    cout << ans.best->score << '\n';  // 全生徒の合計点
    for (auto [s, t, k] : selected) cout << s << ' ' << t << ' ' << k << '\n';
}
```

**標準入力例**

```text
2 4
0 0 0 6
1 1 1 7
0 1 0 9
1 0 1 8
```

**標準出力例**

```text
17
0 1 0
1 0 1
```

**例の読み方**　生徒0に指導員1とテーマ0、生徒1に指導員0とテーマ1を割り当てると、9点と8点で17点です。

#### 04　定員が異なる教室に参加者を割り当てる

各参加者を希望した教室のどれか一つに入れます。教室は空席があってもよく、1人は必ず1席を使います。希望点を合計して最大にします。

**候補表の作り方**　参加者ごとに必須列を1個、座席ごとに任意列を1個作ります。定員2人の教室なら同じ希望に対して席の異なる2行を登録します。定員0の教室には行ができません。

**入力**　`N R M` は人数、教室数、希望の件数。次に教室順の定員（0以上） `R` 個、続いて `参加者ID 教室ID 希望点` を `M` 行。

**出力**　最大合計点の後に、参加者ID順に1人1行で教室ID。全員を入れられなければ `NO`。

**`04_capacity.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, rooms, m;
    cin >> n >> rooms >> m;
    vector<int> first(rooms + 1);
    for (int r = 0; r < rooms; ++r) {
        int capacity;
        cin >> capacity;
        first[r + 1] = first[r] + capacity;
    }

    ExactCover p(n, first.back());  // 必須列は参加者、任意列は全教室の座席
    vector<pair<int, int>> choice;
    for (int i = 0; i < m; ++i) {
        int person, room, score;
        cin >> person >> room >> score;
        for (int s = first[room]; s < first[room + 1]; ++s) {
            p.add_row_with_resources({person}, {s}, score);  // 座席sを使う。sは全座席の中で0始まり
            choice.emplace_back(person, room);               // 行IDと同じ順に記録。席違いは別の行
        }
    }

    const auto ans = p.maximize();  // 座席が違っても教室が同じなら同じ希望点
    if (!ans.best) {                // 満席などのために全員分の席がない
        cout << "NO\n";
        return 0;
    }

    vector<int> assigned(n);
    for (int id : ans.best->rows) {  // 選ばれた座席から教室IDを取り出す
        auto [person, room] = choice[id];
        assigned[person] = room;
    }
    cout << ans.best->score << '\n';  // 実際に選択した希望の合計
    for (int room : assigned) cout << room << '\n';
}
```

**標準入力例**

```text
3 2 5
2 1
0 0 10
0 1 1
1 0 8
1 1 7
2 0 6
```

**標準出力例**

```text
23
0
1
0
```

**例の読み方**　教室0には2人入れます。参加者0と2を教室0、参加者1を教室1にすると、10＋7＋6で23点です。席番号を入れ替えた解もあるので、教室だけの割当数を数える用途では重複に注意します。

#### 05　全員をちょうどK班に分ける

班の候補ごとにメンバーと相性点が与えられます。全員がちょうど1班に所属し、選ばれる班の数もちょうど `K` になるようにします。人数が同じ班だけを選ぶ必要はありません。合計の相性点が最大の案を選びます。

**候補表の作り方**　人の列に加えて、班を置く枠を `K` 個の必須列にします。各候補は枠をちょうど1個使うので、全枠が埋まれば必ず `K` 班です。例04の座席との違いは、枠を余らせられない点です。

**入力**　`N M K` は人数、班候補数、作る班の数。続いて `相性点 人数 メンバーID…` を `M` 行。各班は重複のない1人以上のメンバーで構成します。`K` は1以上です。

**出力**　最大合計点、次に採用した班候補のIDを昇順で1行ずつ。条件を満たせなければ `NO`。

**`05_group_count.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m, k;
    cin >> n >> m >> k;

    ExactCover p(n + k);  // 人n列と班枠k列のすべてをちょうど1回使う
    vector<int> group;
    for (int i = 0; i < m; ++i) {
        int score, len;
        cin >> score >> len;
        vector<int> cols(len);
        for (int& person : cols) cin >> person;

        for (int slot = 0; slot < k; ++slot) {
            cols.push_back(n + slot);
            p.add_row(cols, score);  // 人と班枠を同時に取る。列の内容は登録時に取り込まれる
            group.push_back(i);      // 枠違いの行IDを同じ元候補に対応付ける
            cols.pop_back();         // 次の枠用。空でない班なので同じ班は2回選べない
        }
    }

    const auto ans = p.maximize();  // 枠の入れ替えが別解になるため、単純計数には使わない
    if (!ans.best) {                // 全員をちょうどk班に分けられない
        cout << "NO\n";
        return 0;
    }

    vector<int> selected;
    for (int id : ans.best->rows) selected.push_back(group[id]);  // 班枠の番号を除去
    ranges::sort(selected);
    cout << ans.best->score << '\n';  // 採用したk班の合計点
    for (int id : selected) cout << id << '\n';
}
```

**標準入力例**

```text
4 5 2
100 4 0 1 2 3
8 2 0 1
9 2 2 3
4 1 0
5 3 1 2 3
```

**標準出力例**

```text
17
1
2
```

**例の読み方**　全員で組む候補0は100点ですが、1班にしかなりません。2班という条件を守る候補1と2の合計17点が答えです。二つの枠を入れ替えるだけで同じ班分けが2回数えられるので、この表をそのまま班分けの計数には使えません。

### 場所・時刻・組み合わせの競合

#### 06　授業の開始時刻と教室を決める

各授業について、先生・教室・開始時限の候補と、選んだ場合の得点が与えられます。授業が2時限なら、同じ先生と同じ教室を連続2時限確保します。先生または教室が1時限でも重なる開催候補は同時に採用できません。全授業を開ける案の中で合計点を最大にします。

**候補表の作り方**　授業を必須列にします。任意列は「先生と時限」「教室と時限」の2種類です。時限が違えば同じ先生や教室を何度でも使えます。

**入力**　`N T R H M` は授業数、先生数、教室数、時限数、開催候補数。候補は `授業ID 先生ID 教室ID 開始時限 長さ 得点`。長さは正で、終了は `H` 以下。

**出力**　最大合計点、次に各授業の採用候補IDを授業順に1行ずつ。開講できなければ `NO`。

**`06_timetable.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, teachers, rooms, h, m;
    cin >> n >> teachers >> rooms >> h >> m;

    ExactCover p(n, (teachers + rooms) * h);  // 授業を必須、先生と教室の各時限を任意にする
    vector<int> course(m);
    for (int i = 0; i < m; ++i) {
        int t, r, start, len, score;
        cin >> course[i] >> t >> r >> start >> len >> score;
        vector<int> used;
        for (int j = start; j < start + len; ++j) {
            used.push_back(t * h + j);               // 先生tの時限j
            used.push_back((teachers + r) * h + j);  // 教室rの時限jは先生の範囲の後ろ
        }
        p.add_row_with_resources({course[i]}, used, score);  // 途中の1時限も含めて資源を予約
    }

    const auto ans = p.maximize();  // すべての授業を開く組み合わせの中で最大化
    if (!ans.best) {                // どれかの授業を開けない
        cout << "NO\n";
        return 0;
    }

    vector<int> selected(n);
    for (int id : ans.best->rows) selected[course[id]] = id;  // 候補の登録順は入力順
    cout << ans.best->score << '\n';                         // 合計点
    for (int id : selected) cout << id << '\n';
}
```

**標準入力例**

```text
2 2 2 3 4
0 0 0 0 2 9
1 0 1 1 1 10
1 0 1 2 1 7
1 1 0 1 1 8
```

**標準出力例**

```text
16
0
2
```

**例の読み方**　候補0は先生0を時限0と1に確保します。同じ先生の候補1は時限1が重なるため、授業1には時限2の候補2を選びます。

#### 07　出展者の長方形ブースを重ならないように配置する

会場を方眼に区切り、各出展者に一つずつ長方形のブースを割り当てます。空きマスは残って構いません。各出展者から届いた候補の中で、満足度の合計が最大になる配置を選びます。

**候補表の作り方**　出展者を必須列、会場のマスを任意列とします。長方形が占めるマスを漏れなく同じ行に入れると、一部だけが重なる場合も競合します。

**入力**　`H W N M` は縦、横、出展者数、候補数。続く `M` 行は `出展者ID 左上の行 左上の列 高さ 幅 得点`。長方形は正の大きさで会場内に収まります。

**出力**　最大合計点、続いて `H` 行の配置。各マスに出展者ID、空きマスに `-1`。配置不能なら `NO`。

**`07_exhibition.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int h, w, n, m;
    cin >> h >> w >> n >> m;
    struct Booth { int owner, y, x, height, width, score; };
    vector<Booth> a(m);

    ExactCover p(n, h * w);  // 出展者は必須。空きマスは許すため会場のマスは任意
    for (auto& [owner, y, x, height, width, score] : a) {
        cin >> owner >> y >> x >> height >> width >> score;
        vector<int> cells;
        for (int r = y; r < y + height; ++r) {
            for (int c = x; c < x + width; ++c) cells.push_back(r * w + c);
        }
        p.add_row_with_resources({owner}, cells, score);  // 任意列は0始まり。出展者数を足さない
    }

    const auto ans = p.maximize();  // 各出展者を1回だけ選び、満足度を最大化
    if (!ans.best) {                // 全員を置けない
        cout << "NO\n";
        return 0;
    }

    vector grid(h, vector<int>(w, -1));
    for (int id : ans.best->rows) {  // 行IDから元の長方形を復元
        const auto& b = a[id];
        for (int r = b.y; r < b.y + b.height; ++r) {
            for (int c = b.x; c < b.x + b.width; ++c) grid[r][c] = b.owner;
        }
    }

    cout << ans.best->score << '\n';  // 空きマスには得点を加えない
    for (const auto& row : grid) {
        for (int c = 0; c < w; ++c) cout << (c ? " " : "") << row[c];
        cout << '\n';
    }
}
```

**標準入力例**

```text
2 3 2 4
0 0 0 1 3 9
0 1 0 1 2 7
1 0 2 2 1 10
1 1 1 1 2 5
```

**標準出力例**

```text
17
-1 -1 1
0 0 1
```

**例の読み方**　出展者0の9点の横長ブースと出展者1の10点の縦長ブースは右端の1マスで競合します。出展者0を下段左に置くと、合計17点になります。

#### 08　両立しない企画を避けて採否を決める

各企画には利益があります。会場や時間の都合で、同時に実施できない企画のペアが与えられます。全企画を実施する必要はありません。実施するものの利益を最大にします。

**候補表の作り方**　「企画を実施する」か「見送る」かの決定を必須列にします。禁止ペアごとに任意列を一つ作り、ペアの両端の実施行にだけ入れます。見送りは0点で競合列を使いません。

**入力**　`N M` は企画数と禁止ペア数。次に各企画の利益 `N` 個。続く `M` 行は異なる企画のID `u v`。ペアは順不同です。

**出力**　最大利益と、次の行に実施する企画の数とIDを昇順で表示。全件見送りなら2行目は `0`。

**`08_conflict.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m;
    cin >> n >> m;
    vector<int> gain(n);
    for (int& x : gain) cin >> x;
    vector<vector<int>> conflicts(n);
    for (int e = 0; e < m; ++e) {
        int u, v;
        cin >> u >> v;
        conflicts[u].push_back(e);
        conflicts[v].push_back(e);
    }

    ExactCover p(n, m);  // 各企画の採否を一度決め、各禁止ペアの実施は高々片方
    vector<int> action;
    for (int i = 0; i < n; ++i) {
        p.add_row_with_resources({i}, conflicts[i], gain[i]);  // 実施時だけ競合するペアの列を使う
        action.push_back(i);
        p.add_row({i});      // 見送りも企画iの決定を済ませる。既定の0点
        action.push_back(-1);
    }

    const auto ans = p.maximize();  // 全件見送りが必ず合法で、時間制限もない
    vector<int> selected;
    for (int id : ans.best->rows) {  // 返された行には見送りも含まれる
        if (action[id] >= 0) selected.push_back(action[id]);
    }
    ranges::sort(selected);
    cout << ans.best->score << '\n';  // 実施行の利益の合計
    cout << selected.size();
    for (int i : selected) cout << ' ' << i;
    cout << '\n';
}
```

**標準入力例**

```text
4 2
6 10 7 -2
0 1
1 2
```

**標準出力例**

```text
13
2 0 2
```

**例の読み方**　企画1の利益は10ですが、企画0と2を同時に実施すれば13です。負の利益の企画3は見送ります。

#### 09　隣り合う地区を塗り分ける

地図の地区を、使える色の中から1色ずつ塗ります。隣接する地区には異なる色を使い、一部の地区は指定された色に固定します。合法な塗り方を一つ求めます。

**候補表の作り方**　地区を必須列にします。境界ごとに色数分の任意列を設け、両側が同じ色を選んだときだけ同じ列を使うようにします。違う色なら同じ境界の両側を塗れます。

**入力**　`N M C F seed` は地区数、境界数、色数、指定数、乱数シード（符号なし32ビット整数）。`M` 行の隣接ペアの後に `F` 行の `地区ID 色ID`。自己隣接はなく、指定は各地区1回以下。色は0から `C-1`。

**出力**　地区ID順の色を空白区切りで出力。塗れなければ `NO`。解が複数なら一つで構いません。

**`09_coloring.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m, colors, f;
    unsigned seed;
    cin >> n >> m >> colors >> f >> seed;
    vector<vector<int>> edges(n);
    for (int e = 0; e < m; ++e) {
        int u, v;
        cin >> u >> v;
        edges[u].push_back(e);
        edges[v].push_back(e);
    }

    ExactCover p(n, m * colors);  // 地区は必須、境界と色の組は高々1回
    for (int v = 0; v < n; ++v) {
        for (int c = 0; c < colors; ++c) {
            vector<int> used;
            for (int e : edges[v]) used.push_back(e * colors + c);
            p.add_row_with_resources({v}, used);  // 行IDは登録順から v * colors + c になる
        }
    }

    vector<int> fixed(f);
    for (int& id : fixed) {
        int v, c;
        cin >> v >> c;
        id = v * colors + c;
    }
    ExactCover::Options opt;    // この問い合わせだけに適用する設定
    opt.required_rows = fixed;  // 地区IDではなく行IDを指定。fixedを呼び出し中は保持する
    mt19937 rng(seed);
    const auto ans = p.find_one(opt, rng);  // 生成器を参照渡し。全解の一様抽選ではない
    if (!ans.best) {                       // 指定色の矛盾も含めて解なし
        cout << "NO\n";
        return 0;
    }

    vector<int> color(n);
    for (int id : ans.best->rows) color[id / colors] = id % colors;  // 固定した地区も含む
    for (int i = 0; i < n; ++i) cout << (i ? " " : "") << color[i];
    cout << '\n';
}
```

**標準入力例**

```text
3 3 3 2 42
0 1
1 2
2 0
0 0
1 1
```

**標準出力例**

```text
0 1 2
```

**例の読み方**　三角形の地区0と1を色0、1に固定したので、地区2に残るのは色2です。固定が少ない入力では、シードによって最初に見つかる塗り方が変わることがあります。

### 解の列挙と件数の集計

#### 10　文字列を辞書の単語に分ける全パターンを表示する

空白のない短い文字列を、辞書に載っている単語の列に分解します。同じ単語は別の位置でも使えます。区切り位置の異なる答えをすべて表示します。

**候補表の作り方**　文字列の各位置を必須列にします。単語が一致した場所ごとに、その連続区間を覆う行を作ります。全位置がちょうど1回覆われるので、単語の間に隙間も重複もありません。

**入力**　空白を含まない英小文字列 `S` と辞書サイズ `D`、次に空でない異なる英単語を `D` 個。全解を表示できる短い入力を想定します。

**出力**　1行に1通り、単語を空白で区切って表示。最後に `TOTAL 件数`。解を並べる順序は問いません。

**`10_words.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    string s;
    int d;
    cin >> s >> d;
    const int n = static_cast<int>(s.size());
    ExactCover p(n);  // 文字位置0からn-1を各1回使う
    vector<pair<int, string>> part;
    for (int i = 0; i < d; ++i) {
        string word;
        cin >> word;
        int len = static_cast<int>(word.size());
        for (int pos = 0; pos + len <= n; ++pos) {
            if (s.compare(pos, word.size(), word) != 0) continue;
            vector<int> cells(len);
            iota(cells.begin(), cells.end(), pos);
            p.add_row(cells);              // 一致した位置からlen文字をまとめて覆う
            part.emplace_back(pos, word);  // 登録順で行IDを元の単語に対応付ける
        }
    }

    int64_t total = 0;
    auto visit = [&](span<const int> rows, int64_t) {  // 第2引数の得点は使わない
        vector<pair<int, string>> words;
        for (int id : rows) words.push_back(part[id]);  // rowsはこの関数内でのみ参照できる
        ranges::sort(words);
        for (size_t i = 0; i < words.size(); ++i) {
            cout << (i ? " " : "") << words[i].second;
        }
        cout << '\n';
        ++total;
        return true;  // 次の分解も受け取る
    };

    p.enumerate(visit);  // 時間制限なしで全件訪問。訪問中はpを変更しない
    cout << "TOTAL " << total << '\n';
}
```

**標準入力例**

```text
catsand 4
cat
cats
and
sand
```

**標準出力例**

```text
cat sand
cats and
TOTAL 2
```

**例の読み方**　`catsand` は `cat + sand` と `cats + and` に分けられます。選択行の順序が文字列の左から右になる保証はないので、必ず開始位置で並べます。

#### 11　穴のある床をドミノで埋める方法を上限まで数える

床の空きマスを、縦または横の2マスを占める同じドミノで埋めます。何通りもある場合は指定した件数に達した時点で十分です。

**候補表の作り方**　空きマスだけを必須列にします。上下左右に接する2マスを1行にし、右と下だけを調べて各置き方を1回だけ登録します。ドミノ自体には番号を付けません。

**入力**　`H W L` の後に、`.` が空き、`#` が穴の盤面を `H` 行。`L` は1以上の計数上限です。

**出力**　上限未満で数え終われば `EXACT 件数`、上限に達したら `AT_LEAST 件数`。診断用に標準エラーにも計数結果を出します。

**`11_domino.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int h, w, limit;
    cin >> h >> w >> limit;
    vector id(h, vector<int>(w, -1));
    int n = 0;
    for (auto& row : id) {
        for (int& x : row) {
            char ch;
            cin >> ch;
            if (ch == '.') x = n++;
        }
    }

    ExactCover p(n);  // 穴の列は作らず、空きマスにだけ連番を振る
    for (int r = 0; r < h; ++r) {
        for (int c = 0; c < w; ++c) {
            int a = id[r][c];
            if (a < 0) continue;
            if (c + 1 < w && id[r][c + 1] >= 0) {
                p.add_row({a, id[r][c + 1]});  // 右隣と組む。逆向きは重複するため登録しない
            }
            if (r + 1 < h && id[r + 1][c] >= 0) {
                p.add_row({a, id[r + 1][c]});  // 真下と組む
            }
        }
    }

    const auto ans = p.count_up_to(limit);  // 発見した解がlimit件に達したら停止
    cerr << ans << '\n';                    // CountResultを丸ごと表示。不要ならこの行を削除
    bool done = ans.stop == ExactCover::Stop::exhausted;  // 上限に達した場合は総数未確定
    cout << (done ? "EXACT " : "AT_LEAST ") << ans.count << '\n';  // 確認済みの件数
}
```

**標準入力例**

```text
2 3 3
...
...
```

**標準出力例**

```text
AT_LEAST 3
```

**標準エラー出力例（診断用）**

```text
stop=limit_reached, count=3
```

**例の読み方**　2×3の長方形には実際には3通りあります。上限を3にした場合は3件目で止まるため、表示は「3以上」です。4に替えると「ちょうど3」になります。空きマスが0なら何も置かない1通りです。

#### 12　置けないマスを避けてクイーンの配置を集計する

チェス盤の各行と各列にクイーンを1個ずつ置き、同じ斜めの線に2個置かないようにします。一番上の行のクイーンがどの列にあるかで、解数を分類します。置けないマスは視線を遮りません。

**候補表の作り方**　盤面の行と列を必須列にします。右上がりの斜線は `r+c`、右下がりの斜線は `r-c` が同じです。斜線は各向きに `2N-1` 本ずつあり、どれも空で構いません。

**入力**　`N` の後に、置けるマスを `.`、置けないマスを `#` とした `N` 行の正方形。小規模な盤面を想定します。

**出力**　一番上のクイーンの列が0、1、…、`N-1` である場合の解数を順に表示。解がなければすべて0です。

**`12_queens.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n;
    cin >> n;
    const int lines = 2 * n - 1;
    ExactCover p(2 * n, 2 * lines);  // 盤面の行と列は必須、2方向の斜線は任意
    vector<pair<int, int>> square;
    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            char ch;
            cin >> ch;
            if (ch == '#') continue;
            int a = r + c;
            int b = lines + (r - c + n - 1);
            p.add_row_with_resources({r, n + c}, {a, b});  // 2本の斜線は別の番号範囲
            square.emplace_back(r, c);                     // 行IDから盤面の位置を復元するために保存
        }
    }

    vector<int64_t> hist(n);
    auto visit = [&](span<const int> rows, int64_t) {  // 解の行IDを借りる。点は不要
        for (int id : rows) {                          // 先頭の行IDが盤面の上端とは限らない
            auto [r, c] = square[id];
            if (r == 0) ++hist[c];
        }
        return true;  // すべての配置を集計する
    };

    p.enumerate(visit);  // 訪問者内で集計し、解そのものは保存しない
    for (int c = 0; c < n; ++c) cout << (c ? " " : "") << hist[c];
    cout << '\n';
}
```

**標準入力例**

```text
4
....
....
....
....
```

**標準出力例**

```text
0 1 1 0
```

**例の読み方**　4×4では2解あり、一番上は列1か列2です。途中の解を配列として蓄積する必要はありません。

### 盤面と論理条件

#### 13　数独の解が一つだけか判定し、完成盤を出す

空欄を埋めて、各行・各列・各小ブロックに同じ記号が2回現れないようにします。解なし、唯一解、複数解を区別し、解があれば一つ表示します。

**候補表の作り方**　候補1行が「マス `(r,c)` に記号番号 `v` を置く」です。必須列を、マス、行と記号、列と記号、ブロックと記号の4種類に分けます。先頭の記号 `1` の番号は0です。与えられた数字と一致する候補だけを固定します。

**入力**　小ブロックの一辺 `B`（2、3、4のいずれか）、次に一辺 `N = B × B` の盤面。空欄は `.`。記号は `123456789ABCDEFG` の先頭 `N` 文字です。

**出力**　`NONE`、`UNIQUE`、`MULTIPLE` のいずれか。解がある場合は続けて完成盤を表示します。

**`13_sudoku.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int b;
    cin >> b;
    int n = b * b, area = n * n;
    const string symbols = "123456789ABCDEFG";
    vector<string> board(n);
    for (auto& line : board) cin >> line;

    ExactCover p(4 * area);          // 条件を4種類に分け、それぞれn×n個用意
    p.reserve(n * area, 4 * n * area);  // 全マスに全記号を試し、各行の所属は4個
    vector<int> clues;
    for (int r = 0; r < n; ++r) {
        for (int c = 0; c < n; ++c) {
            int box = (r / b) * b + c / b;
            for (int v = 0; v < n; ++v) {
                array<int, 4> cols{
                    r * n + c,               // このマスを1回使う
                    area + r * n + v,        // 盤面の行rに記号vを1回置く
                    2 * area + c * n + v,    // 盤面の列cに記号vを1回置く
                    3 * area + box * n + v   // ブロック内でも記号vを1回使う
                };
                int id = p.add_row(cols);  // 欠番なく登録するため行IDは (r*n+c)*n+v
                if (board[r][c] == symbols[v]) clues.push_back(id);  // 与えられた数字の行IDを保存
            }
        }
    }

    ExactCover::Options opt;     // 計数と盤面取得で同じ設定を使う
    opt.required_rows = clues;   // 固定の配列は両方の呼び出しが終わるまで保持
    const auto k = p.count_up_to(2, opt);  // 2個見つけたら、それ以上数えなくてよい
    if (k.count == 0) {                    // 今回は無制限なので0件なら解なし
        cout << "NONE\n";
        return 0;
    }
    bool unique = k.stop == ExactCover::Stop::exhausted && k.count == 1;  // 完走と件数を両方確認
    cout << (unique ? "UNIQUE\n" : "MULTIPLE\n");

    const auto ans = p.find_one(opt);  // 計数の戻り値には盤面がないので同じ固定条件で1解を取得
    for (int id : ans.best->rows) {    // 直前に同条件で存在を確認済み。登録順から3値を復元
        board[id / area][id / n % n] = symbols[id % n];
    }
    for (const auto& line : board) cout << line << '\n';
}
```

**標準入力例**

```text
3
53..7....
6..195...
.98....6.
8...6...3
4..8.3..1
7...2...6
.6....28.
...419..5
....8..79
```

**標準出力例**

```text
UNIQUE
534678912
672195348
198342567
859761423
426853791
713924856
961537284
287419635
345286179
```

**例の読み方**　9×9では各候補が4個の条件を満たし、324個の必須列と729候補になります。上限2で数えると、1解しか見つからず最後まで調べ終えた場合にだけ唯一解と断定できます。

#### 14　番号の付いた長方形を回転させ、全枚数を使い切る

手元にある長方形の板を、切らずにすべて使って床を敷き詰めます。各板は90度回転できます。たとえ同じ大きさでも、別の板として番号が付いています。

**候補表の作り方**　床の各マスと各板を両方とも必須列にします。「板iをこの向きでここに置く」という1行には板の列と覆う全マスが入ります。例07の展示と違い、隙間も許しません。

**入力**　`H W P` は床の高さ、幅、板の枚数。続いて `P` 枚の板の高さと幅。各寸法は正。小さな盤面を想定します。

**出力**　敷けたら各マスを覆う板IDを空白区切りで `H` 行。敷けなければ `NO`。

**`14_pieces.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int h, w, pieces;
    cin >> h >> w >> pieces;
    const int area = h * w;
    ExactCover p(area + pieces);  // マスと板の両方を必ず1回ずつ使う
    struct Placement { int piece, y, x, height, width; };
    vector<Placement> where;

    for (int i = 0; i < pieces; ++i) {
        int a, b;
        cin >> a >> b;
        int ways = (a == b ? 1 : 2);  // 正方形の回転は同じ置き方なので一度だけ
        for (int rot = 0; rot < ways; ++rot) {
            for (int y = 0; y + a <= h; ++y) {
                for (int x = 0; x + b <= w; ++x) {
                    vector<int> cols{area + i};
                    for (int r = y; r < y + a; ++r) {
                        for (int c = x; c < x + b; ++c) cols.push_back(r * w + c);
                    }
                    p.add_row(cols);                    // 板iとすべての占有マスを同時に使う
                    where.push_back({i, y, x, a, b});   // 登録した行IDと同じ位置に置き方を記録
                }
            }
            swap(a, b);
        }
    }

    const auto ans = p.find_one();  // 完成形を一つ取得する
    if (!ans.best) {                // 板が置けない、面積が合わない場合など
        cout << "NO\n";
        return 0;
    }

    vector grid(h, vector<int>(w, -1));
    for (int id : ans.best->rows) {  // 各行IDを対応する板と座標に戻す
        auto [piece, y, x, a, b] = where[id];
        for (int r = y; r < y + a; ++r) {
            for (int c = x; c < x + b; ++c) grid[r][c] = piece;
        }
    }
    for (const auto& row : grid) {
        for (int c = 0; c < w; ++c) cout << (c ? " " : "") << row[c];
        cout << '\n';
    }
}
```

**標準入力例**

```text
2 3 2
2 2
1 2
```

**標準出力例**

```text
0 0 1
0 0 1
```

**例の読み方**　2×2の板と、縦1・横2の板を回転した縦2・横1の板で、2×3の床を覆えます。板の左右が逆でも正解です。

#### 15　縦と横のヒントから白黒の絵を復元する

各行と各列の黒マスが、途中に白を挟まない一つの連続した区間になる絵を復元します。ヒント0はその線に黒がないという意味です。複数の黒い区間がある一般の絵合わせパズルはこの例の対象外です。

**候補表の作り方**　各横線と各縦線の塗り方を一つずつ選びます。交点ごとに任意列を2個用意し、横は白なら0側、黒なら1側を使います。縦は逆に白なら1側、黒なら0側です。色が違うと同じ側が重なり、同じ色なら別の側を使うので両立します。

**入力**　`H W`、上から各行の黒の長さ `H` 個、左から各列の黒の長さ `W` 個。長さは0以上、その線のマス数以下です。

**出力**　黒を `#`、白を `.` で表示。両立しなければ `NO`。

**`15_picture.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int h, w;
    cin >> h >> w;
    ExactCover p(h + w, 2 * h * w);  // 各線の選択が必須、各交点に矛盾検出用の任意列を2個
    vector<pair<int, string>> pattern;

    for (int line = 0; line < h + w; ++line) {
        int len;
        cin >> len;
        bool horizontal = line < h;
        int size = horizontal ? w : h;
        int last = len == 0 ? 0 : size - len;  // 全白の候補は1通りだけ
        for (int start = 0; start <= last; ++start) {
            string paint(size, '.');
            vector<int> used;
            for (int j = 0; j < size; ++j) {
                bool black = start <= j && j < start + len;
                if (black) paint[j] = '#';
                int r = horizontal ? line : j;
                int c = horizontal ? j : line - h;
                int side = horizontal ? black : !black;
                used.push_back(2 * (r * w + c) + side);  // 縦と横が異なる色なら同じ任意列になる
            }
            p.add_row_with_resources({line}, used);  // この線の白黒をまとめて選ぶ
            pattern.emplace_back(line, paint);       // 行IDごとに塗り方を保存する
        }
    }

    const auto ans = p.find_one();  // 全線が交点で一致する塗り方を探す
    if (!ans.best) {                // 縦と横の条件が両立しない
        cout << "NO\n";
        return 0;
    }

    vector<string> grid(h);
    for (int id : ans.best->rows) {  // 横線の候補だけで完成盤を取り出せる
        const auto& [line, paint] = pattern[id];
        if (line < h) grid[line] = paint;
    }
    for (const auto& line : grid) cout << line << '\n';
}
```

**標準入力例**

```text
3 3
1 3 1
1 3 1
```

**標準出力例**

```text
.#.
###
.#.
```

**例の読み方**　中央の横線と縦線は全マスが黒です。残りの各線は交点の1マスだけが黒なので十字になります。

#### 16　各ルールを一つ以上の条件で満たすスイッチ設定を探す

いくつかのスイッチをオンかオフにします。「1がオン、または2がオフ」のようなルールが複数あり、すべてのルールを満たす設定を求めます。各ルールで真になる条件が2個以上あっても構いません。

**候補表の作り方**　スイッチごとに値を一つ、ルールごとに成立の根拠を一つ選びます。条件が文中に現れるたびに専用の任意列を作り、根拠の行と、その条件を偽にするスイッチの行が同時に使えないようにします。たとえば「1がオン」を根拠にすると、1をオフにする行と競合します。

**入力**　`N M` はスイッチ数とルール数。続いて各ルールの `K` と条件 `K` 個。ここだけスイッチの入力番号は1始まりです。`+i` はスイッチiがオン、`-i` はオフを意味し、0は使いません。`K = 0` のルールは満たせません。

**出力**　スイッチ1から順にオフを0、オンを1として表示。解がなければ `NO`。

**`16_logic.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m;
    cin >> n >> m;
    vector<array<vector<int>, 2>> conflicts(n);
    vector<int> rule;
    for (int j = 0; j < m; ++j) {
        int k;
        cin >> k;
        while (k-- > 0) {
            int term;
            cin >> term;
            int i = abs(term) - 1;
            int falseValue = term > 0 ? 0 : 1;
            int e = static_cast<int>(rule.size());
            conflicts[i][falseValue].push_back(e);  // この値では条件eを根拠にできない
            rule.push_back(j);
        }
    }

    int occurrences = static_cast<int>(rule.size());
    ExactCover p(n + m, occurrences);  // スイッチと各ルールは必須、各条件の出現は任意
    for (int i = 0; i < n; ++i) {
        for (int v = 0; v <= 1; ++v) {
            p.add_row_with_resources({i}, conflicts[i][v]);  // 先に値の候補を登録。行IDは2*i+v
        }
    }
    for (int e = 0; e < occurrences; ++e) {
        p.add_row_with_resources({n + rule[e]}, {e});  // 条件eをそのルールの成立根拠にする
    }

    const auto ans = p.find_one();  // 設定と成立根拠が矛盾しない解を一つ取得
    if (!ans.best) {                // すべてのルールを満たす設定がない
        cout << "NO\n";
        return 0;
    }

    string setting(n, '0');
    for (int id : ans.best->rows) {  // 根拠の行は出力せず、最初の2*n行から値だけ取り出す
        if (id < 2 * n && id % 2 == 1) setting[id / 2] = '1';
    }
    cout << setting << '\n';
}
```

**標準入力例**

```text
3 3
2 1 2
2 -1 -3
1 3
```

**標準出力例**

```text
011
```

**例の読み方**　最後のルールで3はオンと決まり、2番目のルールで1はオフ、最初のルールで2はオンになります。一般に、同じ設定でも一つのルールに真の条件が二つあれば、どちらを根拠にするかで別解になります。設定の総数を知りたいときは重複に注意します。

### 組み合わせに追加の条件や評価を加える

#### 17　休みの希望を守って総当たり戦を組む

どの2チームも期間中に1度対戦します。同じ日に1チームが出られる試合は1回まで。試合のない日があっても構いません。希望休を守る日程を一つ作ります。

**候補表の作り方**　2チームの組を一つの必須列にします。チームと日の組は任意列です。試合をある日に入れる1行で、両チームのその日の枠を使います。休みがわかっている日は初めから登録を省けます。

**入力**　`N D F` はチーム数（2以上）、日数、休みの件数。続く `F` 行に `チームID 日ID`。1日に開ける試合数には、チーム側の条件以外の上限を設けません。

**出力**　`チームA チームB 日ID` をチームの組の昇順で1試合ずつ。不可能なら `NO`。

**`17_league.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, days, f;
    cin >> n >> days >> f;
    vector<vector<bool>> off(n, vector<bool>(days));
    while (f-- > 0) {
        int a, d;
        cin >> a >> d;
        off[a][d] = true;
    }

    int games = n * (n - 1) / 2;
    ExactCover p(games, n * days);  // 必須は対戦カード、任意はチームごとの日程枠
    vector<array<int, 3>> match;
    int g = 0;
    for (int a = 0; a < n; ++a) {
        for (int b = a + 1; b < n; ++b) {
            for (int d = 0; d < days; ++d) {
                if (off[a][d] || off[b][d]) continue;
                int x = a * days + d, y = b * days + d;
                p.add_row_with_resources({g}, {x, y});  // この試合で両チームの日程枠を使う
                match.push_back({a, b, d});             // 行IDから試合と日付に戻す
            }
            ++g;  // 対戦可能な日が一つもない組の必須列も残す
        }
    }

    const auto ans = p.find_one();  // 全試合が収まる日程を一つ求める
    if (!ans.best) {                // 制限時間なしで全候補を調べても組めなかった
        cout << "NO\n";
        return 0;
    }

    vector<array<int, 3>> schedule;
    for (int id : ans.best->rows) schedule.push_back(match[id]);  // 採用行を対戦表へ戻す
    ranges::sort(schedule);
    for (auto [a, b, d] : schedule) cout << a << ' ' << b << ' ' << d << '\n';
}
```

**標準入力例**

```text
3 3 3
0 2
1 1
2 0
```

**標準出力例**

```text
0 1 0
0 2 1
1 2 2
```

**例の読み方**　日は0始まりなので、入力の `0 2` はチーム0が3日目に休む指定です。例では毎日1チームが休み、残る2チームが対戦します。

#### 18　全都市を一周できる予算内の経路を探す

都市0から出発し、他の全都市を1回ずつ通って0に戻ります。道には向きと料金があります。予算に収まる一周経路を一つ見つけた時点で終了します。

**候補表の作り方**　各都市の出発と到着を別々の必須列にします。この条件だけだと「0と1の往復」「2と3の往復」の二つに分かれても成立します。そこで各解について、0から次の都市をたどり、初めて0に戻るのがちょうどN歩後かを確認します。

**入力**　`N M B` は都市数（2以上）、道の数、予算。続く `M` 行は `出発 到着 料金`。出発と到着は別で、料金と予算は非負。小規模な入力を想定します。

**出力**　合計料金、次の行に出発から帰着までの都市ID。該当しなければ `NO`。停止理由は標準エラー出力へ送ります。

**`18_tour.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m;
    int64_t budget;
    cin >> n >> m >> budget;
    ExactCover p(2 * n);  // 都市ごとに出発と到着を各1回
    vector<pair<int, int>> edge(m);
    for (auto& [u, v] : edge) {
        int64_t cost;
        cin >> u >> v >> cost;
        p.add_row({u, n + v}, cost);  // 行IDは道の入力順。料金をそのまま集計させる
    }

    vector<int> route;
    int64_t total = 0;
    auto visit = [&](span<const int> rows, int64_t cost) {  // costは選んだ道の料金合計
        if (cost > budget) return true;  // 予算を超えたので次の解へ
        vector<int> next(n);
        for (int id : rows) {           // 各都市から出る道が1本ずつ決まっている
            auto [u, v] = edge[id];
            next[u] = v;
        }

        vector<int> path{0};
        for (int step = 1; step <= n; ++step) {
            path.push_back(next[path.back()]);
            if (path.back() == 0 && step < n) return true;  // 短い周回は捨てて続ける
        }
        route = path;  // 借りたrowsを保持せず、必要な経路だけ保存
        total = cost;
        return false;  // 欲しい経路が見つかったので列挙を止める
    };

    ExactCover::Options opt;              // 既定では時間制限なし
    auto stop = p.enumerate(visit, opt);  // 完全被覆を順次検査。訪問中はpを操作しない
    cerr << stop << '\n';                 // Stopを直接表示する
    if (stop == ExactCover::Stop::exhausted) {  // 合格する前にすべて調べ終えた
        cout << "NO\n";
        return 0;
    }
    cout << total << '\n';
    for (int i = 0; i <= n; ++i) cout << (i ? " " : "") << route[i];
    cout << '\n';
}
```

**標準入力例**

```text
4 6 8
0 1 1
1 0 1
2 3 1
3 2 1
1 2 3
3 0 3
```

**標準出力例**

```text
8
0 1 2 3 0
```

**標準エラー出力例（診断用）**

```text
visitor_stop
```

**例の読み方**　二つの往復に分かれる案は合計料金が4でも不合格です。料金8の経路なら全都市を回れます。追加条件を満たす最初の解を返すので、最安の一周を保証する例ではありません。

#### 19　最も低い満足度をできるだけ高くする

同じ人数分の発表枠を、全員に一つずつ配ります。大きく損をする人が出ないように、まず全員の中で最も低い満足度を高くします。その値が同じなら合計が高い案を選びます。

**候補表の作り方**　人と枠をすべて必須にします。各解の「最低点、合計点」という2個の数をこの順で比較します。C++の `pair` は先頭が同じときだけ後の値を比べるので、この優先順位を直接表せます。

**入力**　`N` の後に、各人の各枠への満足度を `N` 行 `N` 列で与えます。負の整数も可。全組み合わせを列挙できる少人数が対象です。

**出力**　最低点と合計点、次の行に各人の枠IDを人の順に表示。同点ならそのうち一つ。

**`19_fairness.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n;
    cin >> n;
    ExactCover p(2 * n);  // 各人に1枠、各枠に1人
    vector<int64_t> value(n * n);
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            cin >> value[i * n + j];
            p.add_row({i, n + j}, value[i * n + j]);  // 全組を順に登録。行IDはi*n+j
        }
    }

    optional<pair<int64_t, int64_t>> best;
    vector<int> slot(n);
    auto visit = [&](span<const int> rows, int64_t sum) {  // sumは全員の合計点
        int64_t low = numeric_limits<int64_t>::max();
        for (int id : rows) low = min(low, value[id]);  // 今回選ばれた中で一番小さい点
        pair key{low, sum};
        if (!best || key > *best) {
            best = key;
            for (int id : rows) slot[id / n] = id % n;  // 借りた行IDから枠番号を保存
        }
        return true;  // より良い割当がないか全件比較
    };

    p.enumerate(visit);  // 全組を許す正方表なので少なくとも1解ある。大人数には不向き
    cout << best->first << ' ' << best->second << '\n';
    for (int i = 0; i < n; ++i) cout << (i ? " " : "") << slot[i];
    cout << '\n';
}
```

**標準入力例**

```text
2
10 5
5 1
```

**標準出力例**

```text
5 10
1 0
```

**例の読み方**　人0を枠0にすると10点、残る人1は1点です。逆にすると両方5点です。合計が11点から10点に下がっても、最低点が1点から5点に上がる後者を採用します。

#### 20　最高点になるペア分けが何通りあるか調べる

全員を2人ずつに分けます。組めるペアと相性点が与えられます。最高の合計点だけでなく、その点を取れる分け方が何通りあるかも知りたいとします。

**候補表の作り方**　各人を必須列、許されたペアを1行にします。最初に最高点を確定し、次に同じ表の全解からその点に達したものだけを数えます。2人の役割に区別はありません。

**入力**　`N M` は人数と許されたペア数。続く `M` 行に `人A 人B 相性点`。2人は異なり、同じ組を逆順も含めて重複登録しません。全列挙できる小規模な入力用です。

**出力**　最高合計点と、その点になるペア分けの件数。全員をペアにできなければ `NO`。

**`20_pairs.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m;
    cin >> n >> m;
    ExactCover p(n);  // 各人がちょうど1ペアに入る
    for (int i = 0; i < m; ++i) {
        int a, b;
        int64_t score;
        cin >> a >> b >> score;
        p.add_row({a, b}, score);  // 順序のないペアを1度だけ登録する
    }

    const auto ans = p.maximize();  // 無制限で最高点を確定する
    if (!ans.best) {                // 例えば人数が奇数なら全員は組めない
        cout << "NO\n";
        return 0;
    }

    int64_t target = ans.best->score;  // この合計に一致する解だけが最適
    int64_t ways = 0;
    auto visit = [&](span<const int>, int64_t sum) {  // ここでは行一覧を使わず得点だけを受け取る
        if (sum == target) ++ways;
        return true;  // 同点の別解も漏らさずに数える
    };

    p.enumerate(visit);  // count_up_toは得点で絞れないので訪問者を使う
    cout << target << ' ' << ways << '\n';
}
```

**標準入力例**

```text
4 6
0 1 6
2 3 4
0 2 5
1 3 5
0 3 1
1 2 1
```

**標準出力例**

```text
10 2
```

**例の読み方**　組（0,1）と（2,3）、組（0,2）と（1,3）はどちらも10点です。残る分け方は2点。全解の数は3、最適解の数は2です。

### 条件の再検討とターンごとの更新

#### 21　どの説明にも必ず登場する原因を特定する

複数の観測を説明したいとします。原因ごとに、発生すれば説明できる観測の一覧があります。各観測をちょうど一つの原因に帰属させるという仮定の下で、必ず発生していたといえる原因を調べます。

**候補表の作り方**　観測を必須列、原因を行にします。一つ解が見つかれば、そこに含まれなかった原因は必須ではありません。含まれた原因だけについて、その行を外しても別の説明が残るか試します。

**入力**　`N M` は観測数と原因の候補数。続く `M` 行は `K 観測ID…`。一つの原因は異なる `K` 個の観測をまとめて説明します。

**出力**　必ず登場する原因の数と、該当する原因IDを昇順に同じ行へ。必須の原因がなければ `0`、説明が一つもなければ `NO`。

**`21_necessary.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m;
    cin >> n >> m;
    ExactCover p(n);  // 観測を一つずつ、過不足なく説明する
    for (int i = 0; i < m; ++i) {
        int k;
        cin >> k;
        vector<int> observations(k);
        for (int& v : observations) cin >> v;
        p.add_row(observations);  // 原因IDと行IDを一致させる
    }

    const auto witness = p.find_one();  // 比較の出発点になる説明を一つ得る
    if (!witness.best) {                 // 説明自体がない場合を区別
        cout << "NO\n";
        return 0;
    }

    vector<int> necessary;
    for (int id : witness.best->rows) {  // この解に入らない原因には、すでに反例がある
        array<int, 1> banned{id};
        ExactCover::Options opt;      // 反復ごとに新しい設定を作り、禁止を累積させない
        opt.forbidden_rows = banned;  // この1行だけを禁止。bannedは呼び出しが終わるまで保持
        auto other = p.find_one(opt);  // 元の表を再利用して代わりの説明を探す
        if (!other.best) necessary.push_back(id);  // 無制限で解なしなら、この原因は不可欠
    }

    ranges::sort(necessary);
    cout << necessary.size();
    for (int id : necessary) cout << ' ' << id;
    cout << '\n';
}
```

**標準入力例**

```text
3 4
1 0
1 1
1 2
2 1 2
```

**標準出力例**

```text
1 0
```

**例の読み方**　観測0は原因0しか説明できません。観測1と2は別々に説明しても、一緒に説明しても構いません。出力の最初の1は件数、続く0は原因IDです。

#### 22　閉鎖や予約を反映し、移動する人を最少にする

座席変更を行います。ある人は特定の席を使えなくなり、別の人には席の予約が入っています。全員に異なる席を割り当て、元の席から動く人数を最少にします。

**候補表の作り方**　各人を必須、各席を任意とし、全員について全席を登録します。元の席なら1点、他の席なら0点。固定と禁止を守りながら合計を大きくすれば、残れる人数が最大になります。

**入力**　`N M F B` は人数、席数、予約数、禁止数。次に元の席IDを人の順に `N` 個（相異なる）。続く `F` 行が予約、さらに `B` 行が禁止。各行は `人ID 席ID` で、各リスト内の同一ペアは重複不可です。

**出力**　移動する最少人数、次の行に人の順で新しい席ID。矛盾するときは `NO`。

**`22_seats.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m, f, b;
    cin >> n >> m >> f >> b;
    vector<int> old(n);
    for (int& s : old) cin >> s;

    ExactCover p(n, m);  // 人は必ず着席、席は空いてもよい
    vector<int> original;
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < m; ++j) {
            int stay = (old[i] == j ? 1 : 0);
            int id = p.add_row_with_resources({i}, {j}, stay);  // 現状維持を得点で評価
            if (stay) original.push_back(id);                   // 元の配置を行IDで保存
        }
    }

    auto read_ids = [&](int count) {
        vector<int> ids(count);
        for (int& id : ids) {
            int i, j;
            cin >> i >> j;
            id = i * m + j;  // 全席を登録した順番から行IDに変換
        }
        return ids;
    };
    auto fixed = read_ids(f);
    auto banned = read_ids(b);

    ExactCover::Options opt;      // 3配列の実体を、この後の呼び出しが終わるまで保持する
    opt.required_rows = fixed;    // 予約は必ず採用する
    opt.forbidden_rows = banned;  // 人と席の特定の組を外す
    opt.hint_rows = original;     // 元の配置が今は不可能でも、ヒントは強制されない
    const auto ans = p.maximize(opt);  // 時間を制限せず、元の席に残れる人数を最大化
    if (!ans.best) {                   // 予約と禁止が衝突した場合もここに来る
        cout << "NO\n";
        return 0;
    }

    vector<int> seat(n);
    for (int id : ans.best->rows) seat[id / m] = id % m;  // 各人に割り当てた席を復元
    cout << n - ans.best->score << '\n';                  // 移動人数は全人数から残留人数を引いた値
    for (int i = 0; i < n; ++i) cout << (i ? " " : "") << seat[i];
    cout << '\n';
}
```

**標準入力例**

```text
3 4 1 1
0 1 2
1 1
0 0
```

**標準出力例**

```text
1
3 1 2
```

**例の読み方**　人1を席1に固定し、人0の席0を禁止します。席3が空いているので人0だけ移れば済みます。元の席の一覧をヒントで渡すだけでは、移動人数を優先してくれません。

#### 23　見積もりの更新・新規提案・一時停止に対応する

毎ターン、複数の仕事をまとめて受ける提案が変わります。全仕事を各1回引き受けてもらう条件で、利益の合計を最大化します。一度休むだけの提案は、次のターンにはまた利用できます。

**候補表の作り方**　仕事が必須列、提案が行です。得点と新しい行は表そのものに書き込みます。一時的な利用停止はその回の設定にだけ入れます。前回の採用行は、次の計算の参考にします。

**入力**　`N M T` は仕事数、初期提案数、更新回数。続く `M` 行は `利益 K 仕事ID…`。各提案は異なる `K` 個を担当します。その後の `T` 行は `S 行ID 新利益`（変更）、`A 利益 K 仕事ID…`（追加）、`B 行ID`（今回だけ停止）のいずれかです。行IDは初期提案の順に0から始まり、追加のたびに続きの番号を振ります。

**出力**　初期状態と各更新直後の最大利益を計 `T+1` 行。不可能な回は `NO`。各回の停止理由と採用行は標準エラー出力に表示します。

**`23_updates.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int n, m, turns;
    cin >> n >> m >> turns;
    ExactCover p(n);  // 仕事の種類は全ターン共通。表を1回だけ作る
    auto add_offer = [&]() {
        int64_t profit;
        int k;
        cin >> profit >> k;
        vector<int> jobs(k);
        for (int& j : jobs) cin >> j;
        p.add_row(jobs, profit);  // 新しい行は末尾に入り、登録済みの行IDは変わらない
    };
    for (int i = 0; i < m; ++i) add_offer();

    vector<int> previous;
    for (int t = 0; t <= turns; ++t) {
        vector<int> banned;
        if (t > 0) {
            char op;
            cin >> op;
            if (op == 'A') {
                add_offer();  // 追加は次回以降も有効
            } else {
                int id;
                cin >> id;
                if (op == 'S') {
                    int64_t profit;
                    cin >> profit;
                    p.set_score(id, profit);  // 差分ではなく、新しい利益そのものを指定
                } else {
                    banned.push_back(id);
                }
            }
        }

        ExactCover::Options opt;      // 毎回設定を作り直し、前回の禁止を解除
        opt.forbidden_rows = banned;  // Bの回だけ該当する行を使えなくする
        opt.hint_rows = previous;     // 前の解を借りて渡す。計算中に配列を書き換えない
        auto ans = p.maximize(opt);   // 現時点の利益と制約で最適化し直す
        cerr << ans << '\n';          // Result全体を診断用に出力。採用行の表示は先頭20件まで
        if (!ans.best) {              // 制限時間なし。解がない回は前のヒントを残す
            cout << "NO\n";
            continue;
        }
        cout << ans.best->score << '\n';  // 合計利益を正式な出力にする
        previous = ans.best->rows;        // 呼び出し終了後に、次回用の行IDをコピーする
    }
}
```

**標準入力例**

```text
2 3 4
4 1 0
5 1 1
7 2 0 1
S 2 12
B 2
A 15 2 0 1
S 3 6
```

**標準出力例**

```text
9
12
9
15
12
```

**標準エラー出力例（診断用）**

```text
stop=exhausted, best={score=9, rows=[0, 1]}
stop=exhausted, best={score=12, rows=[2]}
stop=exhausted, best={score=9, rows=[0, 1]}
stop=exhausted, best={score=15, rows=[3]}
stop=exhausted, best={score=12, rows=[2]}
```

**例の読み方**　初期の利益は9です。行2の利益を12に変え、次の回だけ行2を止めると9に戻ります。新しい行3を追加する回には行2も復活します。最後に行3の利益を下げても、行2の12点は残ります。

#### 24　時間内にロボット全台の次の一手を決める

複数のロボットが一斉に1歩動きます。停止も可能です。盤外には出られず、同じ到着マスに2台は入れません。隣り合う2台が位置を交換する動きも禁止します。空けたマスへ後続が入ることは許し、今の1手の合計点を高くします。

**候補表の作り方**　各ロボットを必須列にします。任意列は到着マスと、隣り合う2マスを結ぶ通路です。通路はどちら向きに通っても同じIDにします。停止は到着マスだけを使います。初期位置が異なるため、全台停止は必ず合法です。

**入力**　`H W N U seed` は高さ、幅、台数、入力後の持ち時間（0～1000000マイクロ秒）、乱数の種（符号なし32ビット整数）。続く `N` 行は `行 列 停止点 上点 右点 下点 左点`。開始マスは全台異なり、盤外への点は無視します。

**出力**　ロボットの入力順に `S U R D L`（停止・上・右・下・左）のいずれかを並べた文字列。標準エラー出力に、取得できた解と最適性が確定したかを表示します。

**`24_robots.cpp`**

```cpp
#include "exact_cover_v09.hpp"  // 完全被覆の候補表と問い合わせを使う
using namespace std;

int main() {
    int h, w, n, us;
    unsigned seed;
    cin >> h >> w >> n >> us >> seed;
    vector<int> start(n);
    vector<array<int, 5>> gain(n);
    for (int i = 0; i < n; ++i) {
        int r, c;
        cin >> r >> c;
        start[i] = r * w + c;
        for (int& x : gain[i]) cin >> x;
    }

    using namespace chrono;
    ExactCover::Options opt;  // 入力後にターンの期限を設定する
    opt.deadline = steady_clock::now() + microseconds(us);  // 表を作る時間も含める
    opt.time_limit_us = 48000;  // 探索呼び出し自体は最大約48ミリ秒。早い方の期限が効く

    const int area = h * w;
    ExactCover p(n, 3 * area);  // 到着にarea個、横・縦の通路に合計2*area個の番号を確保
    const string symbol = "SURDL";
    const int dr[] = {0, -1, 0, 1, 0};
    const int dc[] = {0, 0, 1, 0, -1};
    vector<pair<int, char>> move_of;
    vector<int> stay;
    for (int i = 0; i < n; ++i) {
        int src = start[i];
        for (int d = 0; d < 5; ++d) {
            int r = src / w + dr[d], c = src % w + dc[d];
            if (r < 0 || r >= h || c < 0 || c >= w) continue;
            int dst = r * w + c;
            vector<int> slots{dst};
            if (d != 0) {
                int vertical = (dr[d] != 0 ? 1 : 0);
                slots.push_back(area + 2 * min(src, dst) + vertical);  // 逆向きも共通の通路ID
            }
            int id = p.add_row_with_resources({i}, slots, gain[i][d]);  // 1台の1行動を登録
            move_of.emplace_back(i, symbol[d]);  // 盤外を省いたので行IDの対応表を保存
            if (d == 0) stay.push_back(id);      // 合法な全台停止案を行IDで用意
        }
    }

    opt.hint_rows = stay;  // 検証に時間がかかることもあるので、下で代案も用意する
    mt19937 rng(seed);
    auto ans = p.maximize(opt, rng);  // 呼び出しに使った乱数生成器の状態は進み得る
    string actions(n, 'S');
    if (ans.best) {                  // 時間切れでも、見つかった解は使える
        cerr << *ans.best << '\n';  // Solutionを直接出力。ヒントだけで終わる場合もある
        for (int id : ans.best->rows) {  // 行IDをロボット番号と動作に変換
            auto [i, ch] = move_of[id];
            actions[i] = ch;
        }
    }
    bool optimal = ans.best && ans.stop == ExactCover::Stop::exhausted;  // 解があり、最適性も確定
    cerr << (optimal ? "OPTIMAL\n" : "UNPROVEN\n");
    cout << actions << '\n';  // 未取得なら全台停止。出力と復元の余裕は別に取る
}
```

**標準入力例**

```text
1 3 2 1000000 42
0 0 0 0 8 0 0
0 2 0 0 0 0 6
```

**標準出力例**

```text
RS
```

**標準エラー出力例（診断用）**

```text
score=8, rows=[1, 2]
OPTIMAL
```

**例の読み方**　両端のロボットが中央を狙います。左から入ると8点、右からなら6点なので、時間が十分なら `RS` が最適です。入力の `U` を0に変えると、ヒントを読む前に期限が来ても自前の `SS` を出力できます。
