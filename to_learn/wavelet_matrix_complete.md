# Wavelet Matrix 完全解説

## 区間内の順位・個数・総和・矩形クエリを、ビットごとの探索に変える

「左から何番目か」と「小さい方から何番目か」は、同じ配列でも別の問いである。添字を0から数え、添字1から6までの値が順に 1, 7, 3, 2, 6, 4 だとする。左から4番目の値は2である。では、この6個の中で小さい方から4番目の値は何だろうか。

一度だけなら、6個を取り出してソートすれば、答えが4だと分かる。では、区間を何度も変えて尋ねられたらどうするか。ここでは、区間内の値を並べ直さずに、答えの上位ビットから順に決める方法を考える。第5章でこの「4」がどのように見つかるかを確かめよう。

本稿は競技プログラミングの中級者を対象とし、高校数学に加えて、次の知識を前提とする。

- 配列と半開区間 `[l, r)`
- 累積和
- 2進数とビット演算
- 座標圧縮
- 二分木の基本

本稿では、クエリに答える手順を先に考え、その手順を支える情報を順に導く。

1. まず、1個の多重集合をBinary Trieで探索する。
2. 次に、任意の部分配列を同じように探索するには何が必要かを考える。
3. 各ビットでの安定分割と `rank` が、区間を次の層へ写す仕組みを導く。
4. 小さな配列を使って、構築とクエリを手で最後まで追う。
5. C++20で実装し、各メソッドとコードを対応づける。
6. 競技プログラミングで現れる主要な出題パターンへ展開する。

> **最初に一言でまとめると**
>
> Wavelet Matrixは、元の配列のどこを見るかを「区間」で、どんな値を残すかを「ビット」で指定する。各ビットで並べ替えたときの移動先を調べられるようにしておくと、どの部分配列についても、同じ前処理の結果を使って探索できる。

---

## 目次

1. [Wavelet Matrixで何ができるのか](#1-wavelet-matrixで何ができるのか) → [Binary Trieの復習](#2-まず1個の多重集合をbinary-trieで考える)
2. [部分配列を層間で写す仕組み](#3-本当に欲しいものは部分配列のbinary-trie) → [手作業での構築](#4-wavelet-matrixを手で構築する) → [クエリの追跡](#5-クエリを手で追う)
3. [不変条件](#6-正しさを支える不変条件) → [計算量とメモリ](#7-計算量とメモリ)
4. [C++20基本実装](#8-c20による基本実装) → [総和拡張](#9-総和を扱う拡張) → [座標圧縮](#10-座標圧縮を正しく理解する)
5. [競技プログラミングの16パターン](#11-競技プログラミングで現れる主要パターン) → [2次元実装例](#12-2次元矩形クエリの実装例) → [一般の集約](#13-個数総和以外の集約を付ける)
6. [省メモリBit Vector](#14-省メモリな-rank-用bit-vector) → [他手法との比較](#15-他のデータ構造との比較) → [見抜き方](#16-問題文からwavelet-matrixを見抜くチェックリスト)
7. [典型的な誤り](#17-実装で起きやすい誤り) → [テスト](#18-テスト方法) → [学習手順](#19-段階的な学習手順) → [練習問題](#20-練習問題と読み進める順序)

---

## 1. Wavelet Matrixで何ができるのか

長さ $N$ の静的な整数列を

$$A=(A_ {0},A_ {1},\ldots,A_ {N-1})$$

とする。「静的」とは、構築後に $A_ {i}$ 自体を変更しないという意味である。

区間の左端を含め、右端を含めない。添字も順位も0から数える。冒頭の6個に限って考えると、「左から4番目」は区間の先頭から3個進んだ位置、「小さい方から4番目」は昇順で順位3を指す。前者は位置を指定し、後者は並べたときの順位を指定する。

区間の両端を引数に取る操作は、その区間内の要素だけを対象にする。同じ値が複数回現れれば、出現した回数だけ数える。

Wavelet Matrixの代表的なクエリは次のとおりである。

| クエリ | 意味 | 典型的な計算量 |
|---|---|---:|
| `access(i)` | 元の $A_ {i}$ を復元する | $O(H)$ |
| `count_equal(l,r,x)` | $A_ {i}=x$ の個数 | $O(H)$ |
| `count_less(l,r,x)` | $A_ {i} < x$ の個数 | $O(H)$ |
| `range_freq(l,r,a,b)` | $a\le A_ {i} < b$ の個数 | $O(H)$ |
| `kth_smallest(l,r,k)` | 区間内で昇順0-based $k$ 番目 | $O(H)$ |
| `kth_largest(l,r,k)` | 区間内で降順0-based $k$ 番目 | $O(H)$ |
| `prev_value(l,r,x)` | $x$ 未満の最大値 | $O(H)$ |
| `next_value(l,r,x)` | $x$ 以上の最小値 | $O(H)$ |

ここで $H$ は処理するビット数である。値を座標圧縮して異なる値の個数を $M$ とした場合、通常は $H=O(\log M)$ になる。異なる値が1種類しかないときも、本稿の実装は最低1ビットを使う。

さらに、各層に総和用の情報を追加すると、次の処理もできる。

- 区間 `[l, r)` にあり、値が `[a, b)` に入る要素の総和
- 区間内の小さい方から $k$ 個の総和
- 区間中央値からの絶対値差の総和
- 2次元点群に対する矩形内の個数や重みの総和
- 値をしきい値で選別した上での各種集約

### 1.1 名前から受ける印象について

ここで扱うのは、整数を2進数で書いたときの各桁である。名前にある「Wavelet」や「Matrix」から連想するウェーブレット変換や行列積の知識は必要ない。

次章で学ぶBinary Trieとの関係を先に述べておく。

> **配列全体について各ビットの情報を一度だけ保存し、任意の部分配列に対するBinary Trieの探索を再現する。**

---

## 2. まず、1個の多重集合をBinary Trieで考える

多重集合では、同じ値が2回現れたら2個として扱う。Binary Trieは、各値を同じ桁数の2進数で表し、上の桁から1桁ずつ、0なら一方の枝へ、1ならもう一方の枝へ進んで分類する木である。

3ビットで表せる次の多重集合を考える。

$$S=\lbrace 1,2,3,3,4,6,6\rbrace$$

3ビット表記は次のようになる。

| 値 | 2進表記 |
|---:|:---:|
| 1 | `001` |
| 2 | `010` |
| 3 | `011` |
| 3 | `011` |
| 4 | `100` |
| 6 | `110` |
| 6 | `110` |

最上位ビットから順に分類する。まずは上位2ビットまでの分岐を見てみよう。

```text
全体
├─ 先頭ビット 0: {1,2,3,3}
│  ├─ 次のビット 0: {1}
│  └─ 次のビット 1: {2,3,3}
└─ 先頭ビット 1: {4,6,6}
   ├─ 次のビット 0: {4}
   └─ 次のビット 1: {6,6}
```

各ノードには「ここまでに選んだ上位ビットがすべて同じ」という共通点がある。たとえば根から0、1と進むと、先頭が01の 2, 3, 3 が残る。さらに末尾のビットで分けると、0側は2だけ、1側は3が2個になる。

同じノードから分かれる二つの枝では、0側のどの値も1側のどの値より小さい。これまでの上位ビットが一致し、初めて異なる桁が今の桁だからである。たとえば3ビットでは、先頭が0なら下の2桁を両方1にしても3、先頭が1なら下の2桁が両方0でも4になる。

### 2.1 昇順 $k$ 番目を求める

小さい順に並べたときの0-based $k$ 番目を求めるとする。

根で最上位ビットが0の要素数を $z$ とする。昇順に並べると、最初のこの個数分を0側が占め、その直後から1側が始まる。

- $k < z$ なら、答えの最上位ビットは0である。0側へ進む。
- $k\ge z$ なら、答えの最上位ビットは1である。1側へ進み、 $k\leftarrow k-z$ とする。

同じ判断を次のビットでも行う。1回の判断で1ビットが確定するため、 $H$ ビットなら $O(H)$ 時間で終わる。

例えば $S$ の昇順0-based 4番目、つまり小さい方から数えて5個目を求める。0側の4個が占める順位は0, 1, 2, 3なので、順位4はちょうど1側の先頭に当たる。

1. 最上位ビット0の要素は4個なので、 $4\ge4$。1側へ進み、 $k=4-4=0$。
2. 残った集合は `{4,6,6}`。次のビット0の要素は `{4}` の1個。
3. $0 < 1$ なので0側へ進む。
4. 残りのビットも0となり、答えは `100`、すなわち4である。

### 2.2 $x$ 未満の個数を求める

今度は $S$ のうち $x$ 未満の要素数を求める。

$x$ のビットを上から見る。途中でさらに調べるのは、ここまでに見た桁がしきい値とすべて一致する要素だけである。違う桁が一つでも見つかれば、その時点で大小が決まる。

- $x$ の現在ビットが0なら、値が $x$ 未満になるには現在ビットも0でなければならない。0側へ進む。
- $x$ の現在ビットが1なら、現在ビットが0の値は、その時点で必ず $x$ 未満である。0側の要素数を答えに加え、1側だけを引き続き調べる。

例えば $x=5$、すなわち `101` とする。

1. 最上位ビットは1。0側 `{1,2,3,3}` の4個はすべて5未満なので答えに4を加え、1側 `{4,6,6}` へ進む。
2. 次のビットは0。0側 `{4}` へ進む。
3. 最下位ビットは1。現在の0側 `{4}` を答えに加える。
4. 合計は5個となる。

全ビットが一致した値は、しきい値そのものである。「未満」という条件なので、最後に残った要素を改めて加える必要はない。

### 2.3 値区間の個数は差にする

$a\le v < b$ を満たす要素数は、次の差で求められる。縦棒は条件を満たす要素の個数を表し、重複も含めて数える。

$$\lvert\lbrace v\mid a\le v < b\rbrace\rvert=\lvert\lbrace v\mid v < b\rbrace\rvert-\lvert\lbrace v\mid v < a\rbrace\rvert$$

つまり `count_less(b) - count_less(a)` である。上端より小さいものをいったん全部数え、そこから下端より小さいものだけを取り除く。下端と等しいものは残り、上端と等しいものは最初から数えていない。

次は、毎回異なる部分配列を指定されたときにも、この探索を使えるようにしたい。

---

## 3. 本当に欲しいものは「部分配列のBinary Trie」

配列

$$A=(5,1,7,3,2,6,4,1)$$

に対し、クエリ `[1, 7)` が与えられたとする。対象は

$$A_ {1},A_ {2},\ldots,A_ {6}=(1,7,3,2,6,4)$$

である。

この区間だけを取り出してBinary Trieを作れば、前節と同じ方法で順位や個数を求められる。しかし、クエリごとに木を作るのでは遅い。

一方、配列全体の木で各ノードの個数だけを覚えると、区間外の要素まで含めてしまう。たとえば値1は配列全体に2個あるが、今回の区間には1個しかない。

Wavelet Matrixが解決する問題は、次のように言い換えられる。

> 配列全体を一度前処理するだけで、任意の `[l, r)` に含まれる要素だけを、Binary Trie上でたどれるようにしたい。

そのための中心的な道具が、0/1列に対する `rank` である。各ビットで必要な情報は、区間内に0と1が何個ずつあるか、そして、それぞれが次の層のどこに並ぶかの二つである。どちらも区間の両端までの累積個数から求められる。

### 3.1 `rank1(p)` の定義

ある層の0/1列を $B$ とする。「層」とは、ある1桁を調べる段階のことをいう。この列には、今の並びの各要素からその1桁だけを取り出して記録する。

`rank1(p)` を、半開区間 `[0, p)` に含まれる1の個数と定義する。位置は要素と要素の間にある境界と考える。先頭の境界ならまだ何も読んでいないので0、末尾の境界なら列全体の1の個数になる。

$$\operatorname{rank1}(p)=\lvert\lbrace i\mid 0\le i < p, B_ {i}=1\rbrace\rvert$$

すると `[0, p)` の0の個数は

$$p-\operatorname{rank1}(p)$$

である。

累積和を保存しておけば、`rank1(p)` は $O(1)$ で求められる。先頭に0を置き、ビットを左から一つ読むごとに、その0か1を直前の累積和に足す。両端の累積和の差を取れば、途中の区間についても1の個数が分かる。

### 3.2 1層分の安定分割

現在の配列を、調べているビットが0の要素と1の要素に分ける。

ただし、各グループ内では元の相対順序を保つ。これを**安定分割**という。

```text
現在:      x0 x1 x2 x3 x4 x5 ...
ビット:     1  0  1  0  0  1 ...
次の層:   0の要素を元の順で並べる | 1の要素を元の順で並べる
```

層全体に含まれる0の個数を `mid` とする。次の層では、位置 `[0, mid)` が0側、位置 `[mid, N)` が1側になる。この境目は配列全体を分けた位置なので、クエリの区間を変えても同じ層なら変わらない。

### 3.3 区間を次の層へ写す公式

現在の層で、注目している要素が区間 `[l, r)` に並んでいるとする。

`ones_l = rank1(l)`、`ones_r = rank1(r)` と置く。

`[0, l)` と `[0, r)` にある0の個数は、それぞれ

$$l-\operatorname{rank1}(l); r-\operatorname{rank1}(r)$$

である。したがって、区間 `[l, r)` に含まれるビットが0の要素は、次の層の0側で

$$[l-\operatorname{rank1}(l), r-\operatorname{rank1}(r))$$

に移る。

一方、ビットが1の要素は0側全体の後ろへ移るので、次の層では

$$[\operatorname{mid}+\operatorname{rank1}(l), \operatorname{mid}+\operatorname{rank1}(r))$$

に移る。

コードでは次の4つの端点になる。

```cpp
int ones_l = rank1(l);
int ones_r = rank1(r);

int zero_l = l - ones_l;
int zero_r = r - ones_r;
int one_l  = mid + ones_l;
int one_r  = mid + ones_r;
```

この4本の式が、Wavelet Matrixの最重要部分である。

### 3.4 なぜ写した先も区間になるのか

区間を「左端より前」「区間内」「右端以降」の三つに分けて考えてみよう。

0側だけを考える。現在の列の先頭から順にビットが0の要素を抜き出すと、安定分割後の0側の列になる。どの部分でも1の要素は取り除かれるが、三つの部分の前後関係はそのまま残る。

- `[0, l)` にあるビットが0の要素は、0側の先頭から `zero_l` 個を占める。
- `[0, r)` にあるビットが0の要素は、0側の先頭から `zero_r` 個を占める。
- したがって、元の `[l, r)` にあったビットが0の要素は、その差である `[zero_l, zero_r)` にちょうど並ぶ。

1側では、左端と右端の手前までにある1をそれぞれ数え、両方に `mid` を足す。1側の先頭がどこにあるかは層全体の0の個数で決まる。これに対し、クエリ区間内の0の個数は、0側へ写した区間の長さになる。

これにより、元の区間を特定ビットで絞った結果が、次の層でも1個の連続区間として表せる。

片方のビットが一つもなければ、その側の両端は同じ位置になる。両側の区間の長さを足すと、必ず分割前の区間の長さに戻る。後の手計算では、この二点を意識すると端点の間違いに気づきやすい。

### 3.5 安定分割が必要な理由

0グループと1グループに分けるだけでなく、グループ内の順序を保つ必要がある。

順序を勝手に入れ替えると、元の `[l, r)` に由来する要素が次の層で飛び飛びになり、2端点だけでは表せなくなる。`rank` だけで区間を写せるのは、安定分割しているからである。

たとえば3.2節の図の先頭6個だけを使うと、0側に並ぶのは元の添字が1, 3, 4の三つである。元の添字3と4だけに注目すると、分割後も隣り合う。もし0側を3, 1, 4の順に並べてしまうと、対象外の添字1が間に入ってしまう。

---

## 4. Wavelet Matrixを手で構築する

同じ配列を3ビットで扱う。

$$A=(5,1,7,3,2,6,4,1)$$

各値の2進表記は次のとおりである。

| 添字 | 値 | 2進表記 |
|---:|---:|:---:|
| 0 | 5 | `101` |
| 1 | 1 | `001` |
| 2 | 7 | `111` |
| 3 | 3 | `011` |
| 4 | 2 | `010` |
| 5 | 6 | `110` |
| 6 | 4 | `100` |
| 7 | 1 | `001` |

最上位ビットから順に安定分割する。右端の桁をビット0と呼ぶので、調べる順はビット2、ビット1、ビット0となる。分割後は、列全体を新しい並びのまま次の層に渡す。

### 4.1 ビット2の層

現在の順序は元の配列である。

```text
値:         5  1  7  3  2  6  4  1
ビット2:    1  0  1  0  0  1  1  0
```

次に、各位置の手前までに1が何個あるかを記録する。8個の要素には、先頭と末尾を含めて9個の境界がある。

```text
pref1:      0  1  1  2  2  2  3  4  4
位置:        0  1  2  3  4  5  6  7  8
```

ビットが0の要素は4個なので `mid = 4`。

第5章で使う二つの境界と、両端の境界を抜き出してみよう。各行で、最後の2列の和が読み終えた要素数に一致する。

| 境界の位置 | どこまで読んだか | 1の累積個数 | 0の累積個数 |
|---:|---|---:|---:|
| 0 | まだ読んでいない | 0 | 0 |
| 1 | 添字0まで | 1 | 0 |
| 7 | 添字6まで | 4 | 3 |
| 8 | 添字7まで | 4 | 4 |

左から順に見て、0の要素を前半へ、1の要素を後半へ書き込む。

```text
0側:        1  3  2  1
1側:        5  7  6  4
次の層:     1  3  2  1 | 5  7  6  4
```

たとえば値5はビット2が1である最初の要素なので、後半の先頭、すなわち次の層の位置4へ移る。値7はその次の位置5へ移る。

### 4.2 ビット1の層

今度は、直前に並べ替えた列に対してビット1を見る。前の図の縦線は、直前の分割で二つのグループがどこで分かれたかを示す目印である。今回は縦線の左右を通して、列全体からビット1が0の要素を拾う。

```text
値:         1  3  2  1  5  7  6  4
ビット1:    0  1  1  0  0  1  1  0
pref1:      0  0  1  2  2  2  3  4  4
```

ビットが0の要素は4個である。左の4個からは 1, 1 が、右の4個からは 5, 4 が0側に入る。この順番でつなげる。

```text
0側:        1  1  5  4
1側:        3  2  7  6
次の層:     1  1  5  4 | 3  2  7  6
```

### 4.3 ビット0の層

```text
値:         1  1  5  4  3  2  7  6
ビット0:    1  1  1  0  1  0  1  0
pref1:      0  1  2  3  3  4  4  5  5
```

ビットが0の要素は3個である。

```text
0側:        4  2  6
1側:        1  1  5  3  7
次の層:     4  2  6 | 1  1  5  3  7
```

**同じ値を区別して追う**

次の表では、各欄に「元の添字（値）」を記した。行はその層での位置を表す。各列を上から読むと、ここまでに作った配列の並びになる。

| 位置 | ビット2の層 | ビット1の層 | ビット0の層 | 最後の分割後 |
|---:|---:|---:|---:|---:|
| 0 | 0（5） | 1（1） | 1（1） | 6（4） |
| 1 | 1（1） | 3（3） | 7（1） | 4（2） |
| 2 | 2（7） | 4（2） | 0（5） | 5（6） |
| 3 | 3（3） | 7（1） | 6（4） | 1（1） |
| 4 | 4（2） | 0（5） | 3（3） | 7（1） |
| 5 | 5（6） | 2（7） | 4（2） | 0（5） |
| 6 | 6（4） | 5（6） | 2（7） | 3（3） |
| 7 | 7（1） | 6（4） | 5（6） | 2（7） |

たとえば元の添字6にある値4は、位置6から7、3、0と移る。値1は元の添字1と7に一つずつある。どの桁でもこの2個は同じ側に入るため、必ず添字1のものが先に並ぶ。

### 4.4 実際に保存するもの

基本版のWavelet Matrixが各層に保存するのは、主に次の2種類である。

1. その層の0/1列に対する `rank1` 用の情報
2. その層に含まれる0の総数 `mid`

教育用実装では `rank1` 用に1の累積和をそのまま持つ。本格的な省メモリ実装では、0/1列を64ビット整数に詰め、ブロック単位の累積個数と `popcount` を使う。先ほどの表は移動を確認するためのものなので、元の添字や各層の値をすべて保存する必要はない。

### 4.5 最終層は通常、昇順ではない

この例の最後は

```text
4 2 6 1 1 5 3 7
```

であり、昇順ではない。

最後の分割に使ったのは最下位ビットである。そのため、偶数の 4, 2, 6 が先に並び、奇数の 1, 1, 5, 3, 7 が続く。元の値の大小にかかわらず、最後に使った桁が並び順に最も強く影響する。

順位クエリで答えが求まるのは、探索中に選んだ0側・1側から答えのビットを1つずつ復元するからである。

---

## 5. クエリを手で追う

構築に使った配列で、区間 `[1, 7)` を考える。

```text
元の対象要素: 1, 7, 3, 2, 6, 4
昇順:         1, 2, 3, 4, 6, 7
```

昇順の行は答え合わせ用である。ここからは、今いる層での区間がどのように変わるかに注目する。第4章の表では、まず「ビット2の層」の位置1から6までが対象になる。

### 5.1 昇順0-based 3番目を求める

先頭から順位0, 1, 2, 3と数えると、欲しいのは4個目の4である。ここからは昇順の行を使わずにたどってみよう。

#### ビット2

現在の区間は `[1, 7)`。

ビット2の層で、

```text
rank1(1) = 1
rank1(7) = 4
mid      = 4
```

したがって0側区間は

```text
[1 - 1, 7 - 4) = [0, 3)
```

で、0側の要素数は3個。1側区間は

```text
[4 + 1, 4 + 4) = [5, 8)
```

である。

第4章の表で「ビット1の層」を見ると、0側の位置0から2には 1, 3, 2 が、1側の位置5から7には 7, 6, 4 がある。どちらも3個で、合わせると元の6個になる。間にある位置3の1と位置4の5は、それぞれ元の添字7と0なので区間外である。

現在 $k=3$ なので、 $k < 3$ ではない。1側へ進み、

```text
k = 3 - 3 = 0
答えのビット2 = 1
次の区間 = [5, 8)
```

となる。ここで求めるものは、残った 7, 6, 4 の中で最小の値に変わった。まだ並びの先頭にある7を答えにすることはできない。

#### ビット1

ビット1の層で、

```text
rank1(5) = 2
rank1(8) = 4
mid      = 4
```

0側区間は

```text
[5 - 2, 8 - 4) = [3, 4)
```

で、0側は値4の1個だけである。現在 $k=0$ なので0側へ進む。

```text
答えのビット1 = 0
次の区間 = [3, 4)
```

#### ビット0

ビット0の層で、

```text
rank1(3) = 3
rank1(4) = 3
mid      = 3
```

0側区間は

```text
[3 - 3, 4 - 3) = [0, 1)
```

で、0側は1個。 $k=0$ なので0側へ進む。

答えの3ビットは `100` となる。よって答えは4である。表で追った元の添字6の値と一致する。

判断を表にまとめると次のようになる。

| 調べるビット | 現在区間 | 0側個数 | 判断 | 更新後の $k$ | 答えの接頭辞 |
|---:|:---:|---:|:---:|---:|:---:|
| 2 | `[1,7)` | 3 | 1側 | 0 | `1` |
| 1 | `[5,8)` | 1 | 0側 | 0 | `10` |
| 0 | `[3,4)` | 1 | 0側 | 0 | `100` |

### 5.2 5未満の個数を求める

同じ区間で `count_less(1, 7, 5)` を考える。5は `101` である。今度はしきい値と同じビットの側へ進む。反対側にある値は、この桁で大小が決まるので、まとめて数えるか、まとめて除外する。

#### ビット2は1

しきい値のビット2が1なので、現在区間にある0側の3個（1, 3, 2）はすべて5未満である。答えに3を加え、1側 `[5, 8)` へ進む。

#### ビット1は0

しきい値のビット1が0なので、1側にある7と6は、どちらも5より大きいと分かる。0側 `[3, 4)` だけへ進む。

#### ビット0は1

しきい値のビット0が1なので、現在区間の0側1個（値4）を答えに加える。

合計は

$$3+1=4$$

である。実際、対象の `1,7,3,2,6,4` のうち5未満は `1,3,2,4` の4個である。

### 5.3 値区間 `[a, b)` の個数

例えば `[2, 7)` に入る要素数は

```cpp
count_less(l, r, 7) - count_less(l, r, 2)
```

で求める。7未満は5個、2未満は1個なので、差は4個になる。

対象 `1,7,3,2,6,4` のうち該当するのは `3,2,6,4` の4個である。上端7は含まないことに注意する。

### 5.4 直前値と直後値

`x` 未満の最大値を求めるには、まず `x` 未満の個数を $c$ とする。

- $c=0$ なら存在しない。
- そうでなければ、昇順0-based $c-1$ 番目が答え。

同様に、`x` 以上の最小値は、`x` 未満の個数を $c$ としたときの昇順0-based $c$ 番目である。ただし $c=r-l$ なら存在しない。

この例では5未満が4個ある。昇順の順位0から3までが5未満で、その最後が4である。続く順位4の値は6なので、5を境にした直前値は4、直後値は6になる。個数を求める操作が、次に調べる順位を教えてくれる。

---

## 6. 正しさを支える不変条件

不変条件とは、処理が1段階進んでも成り立ち続ける性質のことである。ここでは、区間、順位、途中までに数えた個数について、それぞれ何を保証したいのかを確認する。

### 不変条件1　現在区間は、元のクエリ区間を現在までのビット条件で絞った要素を表す

最初は元の `[l, r)` そのものである。

ある層で0側へ進むと、現在区間に含まれ、現在ビットが0の要素だけを次の層へ写す。安定分割と `rank` によって、その集合は次の層の1個の連続区間になる。1側を選んだ場合も、分割後の1側の先頭を基準にすれば同じことがいえる。

したがって帰納的に、どの層でも不変条件が成り立つ。

### 不変条件2　順位クエリの $k$ は、現在区間の中での0-based順位である

0側へ進む場合、より小さい側を捨てていないので $k$ は変わらない。

1側へ進む場合、0側の全要素が答えより先に並ぶ。その個数を $z$ とすると、1側内部での順位は $k-z$ になる。すべての桁を選び終わると、残った要素はどれも同じ値である。重複があっても、選んだビットをつなげた値が答えになる。

### 不変条件3　`count_less` の途中答えは、しきい値未満と確定した要素の個数である

しきい値の現在ビットが1なら、現在ビット0の要素は、下位ビットが何であっても必ずしきい値未満になる。そのため0側全体を確定分として加えられる。

しきい値の現在ビットが0なら、現在ビット1の要素は必ずしきい値以上なので捨てられる。

どちらの場合も、次へ進むのは上位ビットがしきい値と一致している要素だけである。一度加えた要素は次の区間に入らないので、二重には数えない。最後まで一致した要素はしきい値と等しく、加える必要がない。これで、しきい値未満の要素をちょうど一度ずつ数えたことになる。

---

## 7. 計算量とメモリ

配列長を $N$、層数を $H$ とする。構築時には各層で配列全体を走査する。クエリでは各層で両端の累積個数を読むだけで、進む区間を決められる。たとえば直前値を求めるときは、個数と順位の探索を1回ずつ行うので、層数に比例する点は変わらない。

| 処理 | 時間計算量 |
|---|---:|
| 構築 | $O(NH)$ |
| `access` | $O(H)$ |
| 完全一致の個数 | $O(H)$ |
| しきい値未満の個数 | $O(H)$ |
| 値区間の個数 | $O(H)$ |
| $k$ 番目 | $O(H)$ |
| 直前値・直後値 | $O(H)$ |

表の構築時間は、ビット列にする整数がすでに用意されている場合のものである。第8章の座標圧縮版では、最初に値のソートと番号への変換を行う。さらに、値を引数に取るクエリでは、異なる値を昇順に並べた配列を二分探索して境界の番号を求める。

理論的なWavelet Matrixでは、層ごとの0/1列をビット列として持ち、全体でおおむね $NH$ ビットと `rank` 用の補助情報を使う。

本稿の教育用実装は理解しやすさを優先し、各位置までの1の個数を32ビット整数で保存する。この実装では $O(NH)$ 個の **整数** を保存するため、ビット列を用いる簡潔データ構造に比べてメモリを多く使う。

例えば $N=200000$、 $H=18$ なら、累積個数だけで約360万個の `int`、約14.4 MBである。 $H=32$ なら約25.6 MBになる。多くの競技環境では実用的だが、複数の付加情報を持たせる場合は制限を確認する必要がある。

---

## 8. C++20による基本実装

ここでは、仕組みとの対応が見えやすい実装を示す。

設計方針は次のとおりである。

- 添字は0-based。
- 区間はすべて半開区間 `[l, r)`。
- `kth_smallest` の $k$ も0-based。
- 低水準クラスは非負の `uint32_t` を扱う。
- 普通の整数問題では、座標圧縮ラッパーを使う。
- XOR順序統計では座標圧縮を使わず、低水準クラスを実値で使う。

### 8.1 基本クラスと座標圧縮ラッパー

前半のクラスは非負整数をそのままビットに分けて扱う。後半のクラスは、小さい値から順に0, 1, 2と番号を振り、その番号の配列を前半のクラスに渡す。これが座標圧縮である。順位を尋ねたときは、返ってきた番号を元の値に戻す。

コードが長いので、最初は次の順に読むと、どの行が手計算に対応するかを見つけやすい。

1. まず8.2節で、両端から次の二つの区間を求める部分を確認する。
2. 8.3節を見て、累積個数と0側の長さをどこで用意するかを確認する。
3. 最初のクラスで、昇順の順位を求めるループと、しきい値未満の個数を求めるループを読み比べる。違いは、どちらへ進み、何を引くか、あるいは加えるかにある。
4. 使い方を先に試す場合は、この節のコードの後ろに8.4節の実行例をつなげる。

```cpp
#include <bits/stdc++.h>
using namespace std;

class RawWaveletMatrix {
public:
    using U = uint32_t;

    RawWaveletMatrix() = default;

    explicit RawWaveletMatrix(const vector<U>& a, int levels = -1) {
        build(a, levels);
    }

    void build(const vector<U>& a, int levels = -1) {
        n_ = static_cast<int>(a.size());

        U mx = 0;
        for (U x : a) mx = max(mx, x);

        int need = max(1, static_cast<int>(bit_width(mx)));
        levels_ = (levels == -1 ? need : levels);

        assert(1 <= levels_ && levels_ <= 32);
        assert(levels_ >= need);

        pref1_.assign(levels_, vector<int>(n_ + 1, 0));
        zero_count_.assign(levels_, 0);

        vector<U> cur = a;
        vector<U> next(n_);

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;

            // 現在の並びに対して、1の累積個数を作る。
            for (int i = 0; i < n_; ++i) {
                pref1_[level][i + 1]
                    = pref1_[level][i] + ((cur[i] >> bit) & 1U);
            }

            zero_count_[level] = n_ - pref1_[level][n_];

            // 0側、1側の順に安定分割する。
            int p0 = 0;
            int p1 = zero_count_[level];

            for (U x : cur) {
                if (((x >> bit) & 1U) == 0) {
                    next[p0++] = x;
                } else {
                    next[p1++] = x;
                }
            }

            cur.swap(next);
        }
    }

    int size() const {
        return n_;
    }

    int levels() const {
        return levels_;
    }

    // 元の配列のA[i]を復元する。
    U access(int i) const {
        assert(0 <= i && i < n_);

        U value = 0;

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;

            int ones_before = pref1_[level][i];
            bool one = pref1_[level][i + 1] != ones_before;

            if (one) {
                value |= (U{1} << bit);
                i = zero_count_[level] + ones_before;
            } else {
                i = i - ones_before;
            }
        }

        return value;
    }

    // [l, r)にvalueが何個あるか。
    int count_equal(int l, int r, U value) const {
        check_range(l, r);

        if (levels_ < 32 && value >= (U{1} << levels_)) {
            return 0;
        }

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;
            auto [zl, zr, ol, or_] = child_ranges(level, l, r);

            if (((value >> bit) & 1U) == 0) {
                l = zl;
                r = zr;
            } else {
                l = ol;
                r = or_;
            }
        }

        return r - l;
    }

    // [0, r)にvalueが何個あるか。
    int rank(U value, int r) const {
        assert(0 <= r && r <= n_);
        return count_equal(0, r, value);
    }

    // [l, r)の昇順0-based k番目。
    U kth_smallest(int l, int r, int k) const {
        check_range(l, r);
        assert(0 <= k && k < r - l);

        U value = 0;

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;
            auto [zl, zr, ol, or_] = child_ranges(level, l, r);

            int zeros = zr - zl;

            if (k < zeros) {
                l = zl;
                r = zr;
            } else {
                value |= (U{1} << bit);
                k -= zeros;
                l = ol;
                r = or_;
            }
        }

        return value;
    }

    // [l, r)の降順0-based k番目。
    U kth_largest(int l, int r, int k) const {
        check_range(l, r);
        assert(0 <= k && k < r - l);
        return kth_smallest(l, r, (r - l - 1) - k);
    }

    // 複数区間を合わせた多重集合の昇順0-based k番目。
    // HLDで木のパスを複数区間に分けた場合などに使える。
    U kth_smallest_multi(vector<pair<int, int>> ranges, int k) const {
        int total = 0;

        for (auto [l, r] : ranges) {
            check_range(l, r);
            total += r - l;
        }

        assert(0 <= k && k < total);

        U value = 0;
        vector<pair<int, int>> zero_ranges;
        vector<pair<int, int>> one_ranges;

        zero_ranges.reserve(ranges.size());
        one_ranges.reserve(ranges.size());

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;

            zero_ranges.clear();
            one_ranges.clear();

            int zeros = 0;

            for (auto [l, r] : ranges) {
                auto [zl, zr, ol, or_] = child_ranges(level, l, r);

                zero_ranges.emplace_back(zl, zr);
                one_ranges.emplace_back(ol, or_);
                zeros += zr - zl;
            }

            if (k < zeros) {
                ranges = zero_ranges;
            } else {
                value |= (U{1} << bit);
                k -= zeros;
                ranges = one_ranges;
            }
        }

        return value;
    }

    // [l, r)にupper未満の値が何個あるか。
    int count_less(int l, int r, uint64_t upper) const {
        check_range(l, r);

        uint64_t universe = (uint64_t{1} << levels_);
        if (upper >= universe) return r - l;

        int answer = 0;

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;
            auto [zl, zr, ol, or_] = child_ranges(level, l, r);

            if ((upper >> bit) & 1ULL) {
                // 0側は、この時点でupper未満と確定する。
                answer += zr - zl;
                l = ol;
                r = or_;
            } else {
                l = zl;
                r = zr;
            }
        }

        return answer;
    }

    // [l, r)にlower以上upper未満の値が何個あるか。
    int range_freq(
        int l,
        int r,
        uint64_t lower,
        uint64_t upper
    ) const {
        check_range(l, r);

        if (lower >= upper) return 0;

        return count_less(l, r, upper)
             - count_less(l, r, lower);
    }

    // [l, r)にあるupper未満の最大値。
    optional<U> prev_value(int l, int r, uint64_t upper) const {
        int count = count_less(l, r, upper);

        if (count == 0) return nullopt;

        return kth_smallest(l, r, count - 1);
    }

    // [l, r)にあるlower以上の最小値。
    optional<U> next_value(int l, int r, uint64_t lower) const {
        int count = count_less(l, r, lower);

        if (count == r - l) return nullopt;

        return kth_smallest(l, r, count);
    }

    // [l, r)にあるA[i] xor maskの昇順0-based k番目。
    // この操作では座標圧縮してはいけない。
    U kth_smallest_xor(int l, int r, int k, U mask) const {
        check_range(l, r);
        assert(0 <= k && k < r - l);

        if (levels_ < 32) {
            assert(mask < (U{1} << levels_));
        }

        U answer = 0;

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;
            auto [zl, zr, ol, or_] = child_ranges(level, l, r);

            bool flip = ((mask >> bit) & 1U) != 0;

            // xor後のビット0に対応するのは、
            // maskの現在ビットが0なら元の0側、1なら元の1側。
            int transformed_zero_count
                = flip ? (or_ - ol) : (zr - zl);

            if (k < transformed_zero_count) {
                if (!flip) {
                    l = zl;
                    r = zr;
                } else {
                    l = ol;
                    r = or_;
                }
            } else {
                answer |= (U{1} << bit);
                k -= transformed_zero_count;

                if (!flip) {
                    l = ol;
                    r = or_;
                } else {
                    l = zl;
                    r = zr;
                }
            }
        }

        return answer;
    }

private:
    int n_ = 0;
    int levels_ = 1;

    // pref1_[level][p]は、その層の[0, p)にある1の個数。
    vector<vector<int>> pref1_;

    // zero_count_[level]は、その層全体にある0の個数。
    vector<int> zero_count_;

    void check_range(int l, int r) const {
        assert(0 <= l && l <= r && r <= n_);
    }

    // 現在層の[l, r)を、次の層の0側と1側へ写す。
    // 戻り値は zero_l, zero_r, one_l, one_r。
    tuple<int, int, int, int> child_ranges(
        int level,
        int l,
        int r
    ) const {
        int ones_l = pref1_[level][l];
        int ones_r = pref1_[level][r];

        int zeros_l = l - ones_l;
        int zeros_r = r - ones_r;

        return {
            zeros_l,
            zeros_r,
            zero_count_[level] + ones_l,
            zero_count_[level] + ones_r
        };
    }
};

template <class T>
class CompressedWaveletMatrix {
public:
    CompressedWaveletMatrix() = default;

    explicit CompressedWaveletMatrix(const vector<T>& a) {
        build(a);
    }

    void build(const vector<T>& a) {
        values_ = a;

        sort(values_.begin(), values_.end());
        values_.erase(
            unique(values_.begin(), values_.end()),
            values_.end()
        );

        assert(values_.size() <= numeric_limits<uint32_t>::max());

        vector<uint32_t> id(a.size());

        for (int i = 0; i < static_cast<int>(a.size()); ++i) {
            id[i] = static_cast<uint32_t>(
                lower_bound(values_.begin(), values_.end(), a[i])
                - values_.begin()
            );
        }

        wm_.build(id);
    }

    int size() const {
        return wm_.size();
    }

    T access(int i) const {
        return values_[wm_.access(i)];
    }

    T kth_smallest(int l, int r, int k) const {
        return values_[wm_.kth_smallest(l, r, k)];
    }

    T kth_largest(int l, int r, int k) const {
        return values_[wm_.kth_largest(l, r, k)];
    }

    T kth_smallest_multi(
        const vector<pair<int, int>>& ranges,
        int k
    ) const {
        return values_[wm_.kth_smallest_multi(ranges, k)];
    }

    int count_less(int l, int r, const T& upper) const {
        uint64_t id = lower_bound(
            values_.begin(),
            values_.end(),
            upper
        ) - values_.begin();

        return wm_.count_less(l, r, id);
    }

    int count_equal(int l, int r, const T& value) const {
        auto it = lower_bound(values_.begin(), values_.end(), value);

        if (it == values_.end() || *it != value) return 0;

        uint32_t id = static_cast<uint32_t>(it - values_.begin());
        return wm_.count_equal(l, r, id);
    }

    int range_freq(
        int l,
        int r,
        const T& lower,
        const T& upper
    ) const {
        if (!(lower < upper)) return 0;

        return count_less(l, r, upper)
             - count_less(l, r, lower);
    }

    optional<T> prev_value(int l, int r, const T& upper) const {
        int count = count_less(l, r, upper);

        if (count == 0) return nullopt;

        return kth_smallest(l, r, count - 1);
    }

    optional<T> next_value(int l, int r, const T& lower) const {
        int count = count_less(l, r, lower);

        if (count == r - l) return nullopt;

        return kth_smallest(l, r, count);
    }

private:
    vector<T> values_;
    RawWaveletMatrix wm_;
};
```

### 8.2 最重要関数 `child_ranges`

実装全体の中で、最も理解すべき関数は `child_ranges` である。返り値の先頭二つは0側の左端と右端、残る二つは1側の左端と右端である。第5章の最初の分割なら、順に0, 3, 5, 8となる。

```cpp
int ones_l = pref1_[level][l];
int ones_r = pref1_[level][r];

int zeros_l = l - ones_l;
int zeros_r = r - ones_r;
```

ここまでは、次の層の0側における区間を計算している。

1側は0側全体の後ろに置かれるため、全体の0個数を加える。

```cpp
int one_l = zero_count_[level] + ones_l;
int one_r = zero_count_[level] + ones_r;
```

順位を求めるときは最初の二つの端点の差が、0側を選ぶかどうかの判断材料になる。特定の値と一致する個数を求めるときは、その値のビットに従って進む。最後まで進んだ区間の長さが出現回数で、途中で区間が空になれば出現回数は0である。

### 8.3 構築コードの対応関係

構築時の

```cpp
pref1_[level][i + 1]
    = pref1_[level][i] + ((cur[i] >> bit) & 1U);
```

は、その層の0/1列に対する `rank1` を作っている。

次の

```cpp
int p0 = 0;
int p1 = zero_count_[level];
```

は、0側の書き込み位置を0、1側の書き込み位置を `mid` から始めるという意味である。

逆に、元の1要素を復元するときは、その位置の直前と直後で1の累積個数を比べる。1増えていれば、その桁は1、変わらなければ0である。その桁に対応する側へ位置を写せば次の桁も読める。第4章の表で元の添字6を追うと、位置6で1、位置7で0、位置3で0を読み、元の値4に戻る。

元の順に走査してそれぞれの領域へ書くので、0側内部と1側内部の順序は保たれる。

### 8.4 Library Checker形式の最小使用例

`Range Kth Smallest` 型の入力に対する使用例である。先に配列長とクエリ数、続いて配列の値を読み、各クエリでは左端、右端、0から数えた順位を受け取る。たとえば第5章の配列で順に 1, 7, 3 を渡すと、出力は4になる。

```cpp
int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int n, q;
    cin >> n >> q;

    vector<long long> a(n);
    for (long long& x : a) cin >> x;

    CompressedWaveletMatrix<long long> wm(a);

    while (q--) {
        int l, r, k;
        cin >> l >> r >> k;

        cout << wm.kth_smallest(l, r, k) << '\n';
    }
}
```

コンパイル例は次のとおりである。

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow main.cpp
```

### 8.5 どのクラスを使うか

通常の大小比較だけが必要なら、次を使う。

```cpp
CompressedWaveletMatrix<long long> wm(a);
```

これにより、負数や $10^{18}$ 程度の値も、座標圧縮後の小さな非負整数として処理できる。

一方、`A_i xor x` の大小順を扱う場合は、座標圧縮後の番号をXORしても意味がない。実値をそのまま `RawWaveletMatrix` に渡し、必要なビット数を明示する。

```cpp
vector<uint32_t> a = ...;
RawWaveletMatrix wm(a, 30);

uint32_t answer = wm.kth_smallest_xor(l, r, k, mask);
```

`levels = 30` なら、配列値とXORマスクがすべて $2^{30}$ 未満であることが必要である。

---

## 9. 総和を扱う拡張

基本版は、各層で0側・1側の**個数**を求める。総和を扱いたいなら、同じ層の並びに対して値の累積和も持てばよい。

### 9.1 `sum_less` の考え方

`count_less` では、しきい値の現在ビットが1のとき、0側の個数を答えへ加えた。

総和版では、同じ場面で0側の値の総和を加える。

各層で、先頭から位置 $p$ の直前までを考える。その中で、現在ビットが0の要素だけを足した累積和を保存する。

```text
pref_zero_sum[level][p]
    = その層の[0, p)にあり、現在ビットが0の値の総和
```

すると `[l, r)` にある0側の総和は

$$\operatorname{prefZeroSum}(r)-\operatorname{prefZeroSum}(l)$$

で得られる。ここで使う両端は分割前の層の位置である。どの要素を足すかは、累積和を作るときにすでに選んである。

### 9.2 手計算例

配列

```text
5, 1, 7, 3, 2, 6, 4, 1
```

の `[1, 7)` にある5未満の値の総和を考える。対象は

```text
1, 7, 3, 2, 6, 4
```

である。

5は `101`。まず第5章と同じく、元の値をそのまま3ビットで表して追う。

1. ビット2が1なので、0側 `1,3,2` の総和6を加え、1側へ進む。
2. ビット1が0なので、0側だけへ進む。この区間で残るのは4。
3. ビット0が1なので、0側にある4を加える。
4. 合計は10。

実際、5未満は `1,3,2,4` で、その総和は10である。

### 9.3 値区間の総和

個数の場合と同じ差分を使う。上端未満の総和には下端未満の項もすべて含まれる。それらの項を取り除けば、下端以上かつ上端未満の項だけが残る。値が負でも、同じ項を引けば消える。

$$\sum_ {l\le i < r, a\le A_ {i} < b} A_ {i}=\operatorname{sumLess}(l,r,b)-\operatorname{sumLess}(l,r,a)$$

### 9.4 小さい方から $k$ 個の総和

`kth_smallest` と同じように層を下る。

- 必要な個数 $k$ が0側の個数以下なら、0側へ進む。
- $k$ が0側の個数より多いなら、0側をすべて採用してその総和を加え、残りを1側から取る。

最後には同じ値だけが残るため、残り個数とその値の積を加えればよい。

ここで `sum_k_smallest(l, r, k)` の $k$ は「採用する個数」を表し、 $0\le k\le r-l$ とする。

第5章の最初の分割では0側に3個ある。引数に同じ3を渡しても、順位を指定するか、個数を指定するかで、選ぶ側が変わる。

| 求めるもの | 0側にあるもの | 次の判断 |
|---|---|---|
| 0から数えて順位3の値 | 順位0, 1, 2の3個 | 順位3は1側の先頭。1側で順位0を探す |
| 小さい方から3個の総和 | 必要な3個がすべてそろう | 0側だけで足りる。求める総和は6 |
| 小さい方から4個の総和 | 必要な4個のうち3個 | まず6を足し、1側で最小の4を選ぶ。合計は10 |

このため、順位の探索では「0側の個数より小さい」、個数の探索では「0側の個数以下」が0側へ進む条件になる。

### 9.5 実装

次のクラスは、`long long` の配列について以下をサポートする。

- `kth_smallest`
- `count_less`
- `sum_less`
- `range_sum`
- `sum_k_smallest`
- `sum_k_largest`

**手計算からコードへ移るときの注意**

この実装では、分岐に使うのは圧縮番号であり、足すのは元の値である。9.2節の配列に現れる異なる値は1から7までなので、5の圧縮番号は4になる。5未満を調べるには、圧縮番号が4未満の要素を選べばよい。

したがって、しきい値のビット列は手計算では101、実装では100となる。区間内の 1, 3, 2, 4 は、圧縮後には最上位ビットがすべて0なので、コードでは最初の層で4個分の総和10を一度に加える。どの層で加えるかが変わっても、選ばれる要素と総和は同じである。

```cpp
class WaveletMatrixSum {
public:
    WaveletMatrixSum() = default;

    explicit WaveletMatrixSum(const vector<long long>& a) {
        build(a);
    }

    void build(const vector<long long>& a) {
        n_ = static_cast<int>(a.size());

        values_ = a;
        sort(values_.begin(), values_.end());
        values_.erase(
            unique(values_.begin(), values_.end()),
            values_.end()
        );

        assert(values_.size() <= numeric_limits<uint32_t>::max());

        vector<uint32_t> cur_id(n_);

        for (int i = 0; i < n_; ++i) {
            cur_id[i] = static_cast<uint32_t>(
                lower_bound(values_.begin(), values_.end(), a[i])
                - values_.begin()
            );
        }

        vector<long long> cur_value = a;

        uint32_t mx = values_.empty()
            ? 0U
            : static_cast<uint32_t>(values_.size() - 1);

        levels_ = max(1, static_cast<int>(bit_width(mx)));

        pref1_.assign(levels_, vector<int>(n_ + 1, 0));
        pref_zero_sum_.assign(
            levels_,
            vector<long long>(n_ + 1, 0)
        );
        zero_count_.assign(levels_, 0);

        original_prefix_sum_.assign(n_ + 1, 0);

        for (int i = 0; i < n_; ++i) {
            original_prefix_sum_[i + 1]
                = original_prefix_sum_[i] + a[i];
        }

        vector<uint32_t> next_id(n_);
        vector<long long> next_value(n_);

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;

            for (int i = 0; i < n_; ++i) {
                bool one = ((cur_id[i] >> bit) & 1U) != 0;

                pref1_[level][i + 1]
                    = pref1_[level][i] + one;

                pref_zero_sum_[level][i + 1]
                    = pref_zero_sum_[level][i]
                    + (one ? 0LL : cur_value[i]);
            }

            zero_count_[level] = n_ - pref1_[level][n_];

            int p0 = 0;
            int p1 = zero_count_[level];

            for (int i = 0; i < n_; ++i) {
                bool one = ((cur_id[i] >> bit) & 1U) != 0;
                int p = one ? p1++ : p0++;

                next_id[p] = cur_id[i];
                next_value[p] = cur_value[i];
            }

            cur_id.swap(next_id);
            cur_value.swap(next_value);
        }
    }

    int size() const {
        return n_;
    }

    long long kth_smallest(int l, int r, int k) const {
        return values_[kth_smallest_id(l, r, k)];
    }

    int count_less(int l, int r, long long upper) const {
        return count_sum_less(l, r, upper).first;
    }

    long long sum_less(int l, int r, long long upper) const {
        return count_sum_less(l, r, upper).second;
    }

    long long range_sum(
        int l,
        int r,
        long long lower,
        long long upper
    ) const {
        if (lower >= upper) return 0;

        return sum_less(l, r, upper)
             - sum_less(l, r, lower);
    }

    long long total_sum(int l, int r) const {
        check_range(l, r);

        return original_prefix_sum_[r]
             - original_prefix_sum_[l];
    }

    // [l, r)の小さい方からk個の総和。
    long long sum_k_smallest(int l, int r, int k) const {
        check_range(l, r);
        assert(0 <= k && k <= r - l);

        if (k == 0) return 0;

        long long answer = 0;
        uint32_t id = 0;

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;
            auto [zl, zr, ol, or_] = child_ranges(level, l, r);

            int zeros = zr - zl;

            long long zero_sum
                = pref_zero_sum_[level][r]
                - pref_zero_sum_[level][l];

            if (k <= zeros) {
                l = zl;
                r = zr;
            } else {
                answer += zero_sum;
                k -= zeros;
                id |= (uint32_t{1} << bit);
                l = ol;
                r = or_;
            }
        }

        if (k > 0) {
            answer += static_cast<long long>(k) * values_[id];
        }

        return answer;
    }

    // [l, r)の大きい方からk個の総和。
    long long sum_k_largest(int l, int r, int k) const {
        check_range(l, r);
        assert(0 <= k && k <= r - l);

        return total_sum(l, r)
             - sum_k_smallest(l, r, (r - l) - k);
    }

private:
    int n_ = 0;
    int levels_ = 1;

    vector<long long> values_;
    vector<vector<int>> pref1_;
    vector<vector<long long>> pref_zero_sum_;
    vector<int> zero_count_;
    vector<long long> original_prefix_sum_;

    void check_range(int l, int r) const {
        assert(0 <= l && l <= r && r <= n_);
    }

    tuple<int, int, int, int> child_ranges(
        int level,
        int l,
        int r
    ) const {
        int ones_l = pref1_[level][l];
        int ones_r = pref1_[level][r];

        int zeros_l = l - ones_l;
        int zeros_r = r - ones_r;

        return {
            zeros_l,
            zeros_r,
            zero_count_[level] + ones_l,
            zero_count_[level] + ones_r
        };
    }

    uint32_t kth_smallest_id(int l, int r, int k) const {
        check_range(l, r);
        assert(0 <= k && k < r - l);

        uint32_t id = 0;

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;
            auto [zl, zr, ol, or_] = child_ranges(level, l, r);

            int zeros = zr - zl;

            if (k < zeros) {
                l = zl;
                r = zr;
            } else {
                id |= (uint32_t{1} << bit);
                k -= zeros;
                l = ol;
                r = or_;
            }
        }

        return id;
    }

    // upper未満の要素について、個数と総和を同時に返す。
    pair<int, long long> count_sum_less(
        int l,
        int r,
        long long upper
    ) const {
        check_range(l, r);

        uint64_t threshold = lower_bound(
            values_.begin(),
            values_.end(),
            upper
        ) - values_.begin();

        uint64_t universe = (uint64_t{1} << levels_);

        if (threshold >= universe) {
            return {r - l, total_sum(l, r)};
        }

        int count = 0;
        long long sum = 0;

        for (int level = 0; level < levels_; ++level) {
            int bit = levels_ - 1 - level;
            auto [zl, zr, ol, or_] = child_ranges(level, l, r);

            if ((threshold >> bit) & 1ULL) {
                count += zr - zl;
                sum += pref_zero_sum_[level][r]
                     - pref_zero_sum_[level][l];

                l = ol;
                r = or_;
            } else {
                l = zl;
                r = zr;
            }
        }

        return {count, sum};
    }
};
```

### 9.6 別の重み $X_ {i}$ を足す場合

値による選別条件は $A_ {i}$ で決めるが、足したいものは別の $X_ {i}$ という問題も多い。

$$\sum_ {l\le i < r, a\le A_ {i} < b} X_ {i}$$

この場合、構築時に `cur_id` は $A_ {i}$ の圧縮番号、`cur_value` は $X_ {i}$ とする。安定分割するときは、IDと重みを必ず同じ移動先へ送る。

`sum_less` と `range_sum` の仕組みはそのまま使える。しきい値が大きく区間全体の総和を返す場合もあるので、元の並びの累積和も重みで作る。

ただし「小さいキーを持つ要素から $k$ 個選んだときの重み総和」は、同じキーを持つ要素のどれを選ぶかで答えが変わることがある。そのため `sum_k_smallest` を一般重みへそのまま拡張する場合は、同値時の規則まで定義する必要がある。

たとえば同じキーなら元の添字が小さい方を優先すると決める。安定分割を繰り返しても、同値の要素は元の順序を保つ。最後の並びで重みの累積和を用意しておけば、残った区間の先頭から必要な個数分だけを足せる。

### 9.7 `long long` のオーバーフロー

$N$ 個の値を足すため、各値が最大 $V$ なら総和は最大でおおむね $NV$ になる。

例えば $N=2\times10^5$、 $V=10^{18}$ では `long long` に収まらない。制約に応じて `__int128_t` を使う。最終的な答えが小さくても、累積和を作る途中や、二つの総和を引く前の値が収まるかを確認する。

---

## 10. 座標圧縮を正しく理解する

通常の順位・個数クエリでは、値を座標圧縮してよい。

異なる値を昇順に並べ、各値をその順位へ置き換える。

```text
元の値:   -10, 100, 7, -10, 50
異なる値: -10, 7, 50, 100
圧縮番号:   0, 3, 1,   0,  2
```

しきい値が配列に現れないときはどうするか。たとえば8未満の個数を求めたい。異なる値の列で8以上の最初の値は50で、その番号は2である。したがって番号2未満、つまり番号0と1を数えればよい。元の配列で該当するのは −10, 7, −10 の3個である。

### 10.1 保存される性質

座標圧縮は次を保存する。

- 等しいかどうか
- 小さいかどうか
- 昇順で何番目か
- 値区間への所属

したがって、次のクエリに使える。

- $k$ 番目
- $x$ 未満の個数
- `[a, b)` の個数
- 直前値・直後値
- 元の値または別の重みの総和（圧縮番号で選び、対応する元の値や重みを足す）

### 10.2 保存されない性質

座標圧縮はビット表現を保存しない。

例えば元の値7と8が圧縮後に0と1になったとしても、`7 xor x` と `0 xor x` は無関係である。圧縮番号が隣り合っていても、元の値の差が1とは限らない。近い値を探す場合も、距離の比較には元の値を使う。

したがって、次のような問題では元の非負整数をそのまま使う。

- `A_i xor x` の最小値
- `A_i xor x` の $k$ 番目
- 特定ビットの意味自体が問題に関係する処理

### 10.3 負数を含む場合

普通の大小比較なら、圧縮ラッパーを使えば負数もそのまま扱える。

生のビット表現で符号付き整数順を扱う方法として、固定長整数の符号ビットだけを反転し、符号なし整数として比較する手法もある。しかし、符号変換やシフトの注意点が増えるため、XORを必要としないなら座標圧縮の方が安全である。

---

## 11. 競技プログラミングで現れる主要パターン

Wavelet Matrixを使う問題は、表面上はさまざまである。しかし、内部では「添字範囲」と「値の範囲または順位」を同時に扱う形へ帰着することが多い。

まず全体像を示す。

| 分類 | 問題で要求されるもの | 主な操作・変換 |
|---|---|---|
| 1次元順位 | 部分配列の $k$ 番目、中央値、最小・最大 | `kth_smallest` |
| 1次元個数 | `x` 未満、`[a,b)`、完全一致 | `count_less`, `range_freq` |
| 近傍探索 | `x` に最も近い値、直前・直後 | 個数と $k$ 番目の組合せ |
| 条件付き総和 | 値がしきい値以下の要素だけ足す | `sum_less`, `range_sum` |
| 順位付き総和 | 小さい方から $k$ 個の総和 | `sum_k_smallest` |
| XOR | `A_i xor x` の最小値・ $k$ 番目 | 子の優先順をビットごとに反転 |
| 2次元 | 矩形内の個数・総和・順位 | 一方の座標でソート |
| 木 | 部分木やパス上の順位・個数 | Euler Tour、HLD |
| 異なる種類数 | 区間内のdistinct数 | 直前出現位置へ変換 |
| 頻出値 | 一定回数以上現れる値 | Trieノードを列挙・枝刈り |
| 動的重み | キーは固定、重みだけ更新 | 各層にFenwick木などを追加 |

パターン1〜7では、与えられた区間から何を取り出すかを考える。8〜12では、点群や木などを配列の区間に読み替える。13〜16では、探索する枝を増やしたり、各層に補助情報を持たせたりすると、どこまで扱えるかを確認する。

---

### パターン1　部分配列の $k$ 番目・中央値・最小値・最大値

#### 問題の形

クエリごとに `[l, r)` と $k$ が与えられ、区間内の昇順または降順 $k$ 番目を求める。

#### 使う操作

```cpp
wm.kth_smallest(l, r, k);  // 昇順0-based
wm.kth_largest(l, r, k);   // 降順0-based
```

#### 派生

長さを $m=r-l$ とする。

- 最小値は `kth_smallest(l, r, 0)`
- 最大値は `kth_smallest(l, r, m - 1)`
- 下側中央値は `kth_smallest(l, r, (m - 1) / 2)`
- 上側中央値は `kth_smallest(l, r, m / 2)`

要素数が偶数で、中央2要素の平均を中央値とする場合は、中央2要素を別々に取得して平均する。整数除算やオーバーフローに注意する。

#### 重複値

多重集合として扱うので、同じ値も個数分だけ順位を占める。

```text
区間の値: 1, 2, 2, 2, 8
0番目: 1
1番目: 2
2番目: 2
3番目: 2
4番目: 8
```

#### 計算量

1クエリ $O(H)$。

---

### パターン2　しきい値以下・値区間・完全一致の個数

#### 問題の形

次のような表現が現れる。

- `x` 未満はいくつか
- `x` 以下はいくつか
- `[a, b)` に入る値はいくつか
- 値 `x` は何回現れるか

#### 使う操作

```cpp
wm.count_less(l, r, x);
wm.range_freq(l, r, a, b);
wm.count_equal(l, r, x);
```

`x` 以下の個数は数学的には `x + 1` 未満の個数である。

```cpp
wm.count_less(l, r, x + 1);
```

ただし `x` が型の最大値かもしれない場合、`x + 1` は危険である。座標圧縮ラッパーに `count_less_equal` を追加し、`upper_bound` で圧縮番号を求める方が安全である。掲載した基本クラスの範囲で済ませるなら、未満の個数と完全一致の個数を足してもよい。

#### 二分探索の判定にも使える

「区間内で $x$ 以下の値が少なくとも $k$ 個あるか」は単調な判定になる。しきい値を大きくしても、条件を満たす要素数は減らないからである。

ただし、Wavelet Matrix自身が直接 $k$ 番目を求められるため、単純な順位クエリで値について二分探索する必要はない。二分探索が必要なのは、答えが別の式に入る場合である。

---

### パターン3　直前値・直後値・区間内で最も近い値

#### 問題の形

- 区間内で $x$ 未満の最大値
- 区間内で $x$ 以上の最小値
- 区間内で $x$ との差の絶対値が最小の値

#### 直前値

`x` 未満の個数を $c$ とする。

- $c=0$ なら存在しない。
- それ以外なら、昇順 $c-1$ 番目。

```cpp
auto p = wm.prev_value(l, r, x);
```

#### 直後値

`x` 未満の個数を $c$ とする。

- $c=r-l$ なら存在しない。
- それ以外なら、昇順 $c$ 番目。

```cpp
auto q = wm.next_value(l, r, x);
```

#### 最も近い値

直前候補と直後候補を両方求め、差の絶対値を比較する。しきい値より小さい側では最大の値が最も近く、しきい値以上の側では最小の値が最も近い。片方しか存在しなければその候補を選び、空区間ならどちらも存在しない。

```cpp
auto p = wm.prev_value(l, r, x);
auto q = wm.next_value(l, r, x);
```

ここで `prev_value` は厳密に $x$ 未満、`next_value` は $x$ 以上としている。そのため区間に $x$ 自身があれば、直後候補として差0で取得できる。

差を計算するとき、符号付き整数の端では `abs(a - b)` 自体がオーバーフローすることがある。必要なら `__int128_t` へ変換してから引く。

---

### パターン4　区間中央値と絶対値差の総和

#### 問題の形

区間内の値から $x$ を選び、

$$\sum_ {l\le i < r}\lvert A_ {i}-x\rvert$$

を最小化したい、または中央値からの距離総和を求めたい。

絶対値差の総和を最小にする $x$ は中央値である。

その理由は、小さい順に並べた列の両端から一つずつペアを作ると分かる。たとえば第5章の 1, 2, 3, 4, 6, 7 なら、組は「1と7」「2と6」「3と4」である。

ある組の2点の間にいる限り、一方に近づいた分だけ他方から遠ざかるので、距離の和は一定である。外へ出れば和は増える。

すべての組の間に同時に入る範囲は、中央の3から4までである。区間内の値から選ぶなら3と4のどちらでもよい。要素数が奇数なら中央に1個余り、その値を選べば、すべての組の距離の和を最小にしたまま、余った1個への距離も0にできる。

#### Wavelet Matrixで必要な情報

1. 中央値 $m$
2. $m$ 未満の個数 $c_ {L}$ と総和 $s_ {L}$
3. $m$ より大きい個数 $c_ {R}$ と総和 $s_ {R}$

左側では、それぞれの値を中央値まで増やす。中央値を左側の個数分だけ足し、元の値の総和を引くと、距離の和は次のようになる。

$$m c_ {L}-s_ {L}$$

右側では、それぞれの値から中央値を引くので、引き算の向きが逆になる。

$$s_ {R}-m c_ {R}$$

したがって合計は

$$m c_ {L}-s_ {L}+s_ {R}-m c_ {R}$$

である。

#### 同値要素の扱い

$m$ と等しい要素の寄与は0なので、左にも右にも入れなくてよい。

次は計算の手順を示す疑似コードである。完全一致の個数を返す関数は第8章の基本クラスにある。第9章の総和クラスだけを使う場合は、右側に中央値と等しい要素も含めてよい。全体から左側の個数と総和をそれぞれ引いて右側を求めれば、同値要素の分は右側の式で相殺される。

```text
len   = r - l
m     = kth_smallest(l, r, (len - 1) / 2)
cL    = count_less(l, r, m)
sL    = sum_less(l, r, m)
cEqual = count_equal(l, r, m)
sTotal = total_sum(l, r)
cR    = len - cL - cEqual
sR    = sTotal - sL - m * cEqual
answer = m * cL - sL + sR - m * cR
```

積と総和は `long long` を超える可能性があるため、制約次第では `__int128_t` を使う。

---

### パターン5　添字範囲と値範囲の両方で絞った総和

#### 問題の形

$$\sum_ {l\le i < r, a\le A_ {i} < b} A_ {i}$$

または、別の重み $X_ {i}$ があり、

$$\sum_ {l\le i < r, a\le A_ {i} < b} X_ {i}$$

を求める。

#### 捉え方

各要素を2次元の点

$$(i,A_ {i})$$

と見る。

条件は、添字軸で `[l, r)`、値軸で `[a, b)` の長方形に入る点を選ぶという意味になる。

Wavelet Matrixは、添字方向の順序を保ちながら値方向をBinary Trieで絞るため、この種の「添字と値の矩形」に強い。

#### 使う操作

```cpp
wm.range_sum(l, r, a, b);
```

`A_i <= x` の総和なら、上端を安全に処理できる `sum_less_equal` を追加するか、値域上 `x + 1` が安全なら次のようにする。

```cpp
wm.sum_less(l, r, x + 1);
```

AtCoder ABC339 G `Smaller Sum` は、この型の代表例である。クエリが直前の答えで暗号化されているためオフライン処理しにくく、オンラインで高速に答えられるデータ構造が必要になる。

---

### パターン6　小さい方から $k$ 個の総和・予算内で選べる個数

#### 問題の形

- 区間内の小さい方から $k$ 個を選んだ総和
- 大きい方から $k$ 個を選んだ総和
- 予算 $S$ 以下で安いものを最大何個買えるか
- ある水準まで全要素を引き上げる費用

#### 小さい方から $k$ 個

```cpp
long long cost = wm.sum_k_smallest(l, r, k);
```

#### 予算内の最大個数

安い順に選ぶと、同じ個数を買う組合せの中で合計金額が最小になる。選んだ品物より安い品物が残っていれば、交換するたびに合計が下がるためである。

価格が非負なら、`sum_k_smallest(l, r, k) <= S` は $k$ に関して単調である。したがって、予算内で買える最大の $k$ を二分探索できる。

判定の向きを確認しよう。個数を小さい順に試すとき、次の並びは逆である。

```text
false false ... false true true
```

$k$ が増えるほど総額は増えるか、価格が0なら同じままである。いったん予算を超えると、それ以降は買えない。したがって、判定 `sum <= S` は次の向きに並ぶ。

```text
true true ... true false false
```

すべて買える場合は、最後まで真になる。

1回の判定が $O(H)$、二分探索が $O(\log N)$ なので、1クエリ $O(H\log N)$ となる。

より高度には、Wavelet Matrixを1回上から下へたどり、0側全体を買えるかを総和で判断することで $O(H)$ にできる。

0側をすべて買えるなら、その個数を確保し、代金を引いた残りの予算で1側を調べる。買い切れないなら0側だけに絞る。区間が空になったらそこで終える。最後に同じ価格の品物が残ったら、価格が0ならすべて、正なら残額で買える個数と残った個数の小さい方を取る。

#### 引き上げ費用

区間内の各値を少なくとも $x$ にする費用を

$$F(x)=\sum_ {l\le i < r}\max(x-A_ {i},0)$$

とする。

$x$ 未満の要素数を $c(x)$、その総和を $s(x)$ とすると、

$$F(x)=x c(x)-s(x)$$

である。目標以上の値には費用がかからない。目標未満の各値には「目標から現在の値を引いた分」が必要なので、目標を該当個数分だけ足してから、現在の値の総和を引いている。

`count_less` と `sum_less` があれば $F(x)$ を $O(H)$ で計算できる。 $F(x)$ は $x$ に関して単調非減少なので、`F(x) <= S` を満たす最大の $x$ を二分探索できる。

二分探索の回数が層数と同程度なら、全体は $O(H^2)$ 相当になる。座標圧縮した場合は、元の値域での二分探索の回数と、圧縮後のビット数を分けて見積もる。さらに最適化するなら、ビットを上から決めながら個数と総和を持ち回り、Wavelet Matrix内部で直接探索する。

---

### パターン7　XOR後の最小値・最大値・ $k$ 番目

#### 問題の形

区間内の各値に同じ $x$ をXORし、

$$A_ {i}\oplus x$$

の最小値、最大値、または $k$ 番目を求める。

#### なぜ通常の順位探索を少し変えるだけでよいか

現在ビットで、XORマスクのビットが0なら、元のビット順は変わらない。

```text
元0 xor 0 = 0
元1 xor 0 = 1
```

マスクのビットが1なら、大小の役割が逆転する。

```text
元0 xor 1 = 1
元1 xor 1 = 0
```

したがって、マスクの現在ビットが1の層では、元の1側を「XOR後の0側」、元の0側を「XOR後の1側」とみなす。

本稿の `kth_smallest_xor` はこの入れ替えを実装している。返すのはXORした後の値である。たどる区間は元のビットで決まり、答えに書き込むビットはXOR後のものである。

#### 最小XOR

```cpp
uint32_t answer = wm.kth_smallest_xor(l, r, 0, x);
```

#### 注意

座標圧縮番号をXORしてはいけない。元のビット列をそのまま保存し、配列値とすべてのマスクを覆う層数を指定する。

---

### パターン8　2次元点群の矩形個数・矩形総和・矩形内順位

#### 問題の形

点 $(x_ {i},y_ {i})$ が与えられ、クエリごとに

$$L\le x_ {i} < R; D\le y_ {i} < U$$

を満たす点の個数や重みの総和を求める。

#### 1次元配列へ変換する

1. 点を $x_ {i}$ の昇順にソートする。
2. その順に $y_ {i}$ を並べた配列 $Y$ を作る。
3. $x$ 条件を二分探索で添字区間 `[l, r)` に変える。
4. $Y$ の `[l, r)` に対して、値区間 `[D, U)` のクエリを行う。

```cpp
int l = lower_bound(xs.begin(), xs.end(), L) - xs.begin();
int r = lower_bound(xs.begin(), xs.end(), R) - xs.begin();

int count = wm.range_freq(l, r, D, U);
```

同じ $x$ 座標の点が複数あっても、`lower_bound` による半開区間なら正しく扱える。左端では左の境界上にある最初の点から取り、右端では右の境界上にある最初の点の手前で止める。こうすれば同じ横座標を持つ点を途中で分けずに済む。

#### 重み付き矩形総和

点に重み $w_ {i}$ があるなら、キーを $y_ {i}$、加算値を $w_ {i}$ とした総和拡張を使う。

#### $x$ 範囲内で $y$ の $k$ 番目

`[l, r)` の `kth_smallest` をそのまま使う。

さらに $D\le y_ {i} < U$ に制限した中での $k$ 番目なら、まず

```text
offset = count_less(l, r, D)
count  = range_freq(l, r, D, U)
```

を求める。 $0\le k < count$ なら、全体の昇順 `offset + k` 番目が答えである。縦座標を昇順に並べると、下端未満の点の直後に、長方形に入る点が連続して並ぶ。したがって、下端未満の点の個数だけ順位をずらしている。

#### 計算量

$x$ の二分探索が $O(\log N)$、Wavelet Matrixクエリが $O(H)$。 $y$ を圧縮すれば $H=O(\log N)$ なので、全体で $O(\log N)$ と表せる。

---

### パターン9　木の部分木クエリ

#### 問題の形

根付き木の頂点に値があり、頂点 $v$ の部分木に対して

- $k$ 番目
- 値区間の個数
- 条件付き総和

などを求める。

#### Euler Tourで区間化する

DFSで頂点へ入った時刻を `tin[v]`、部分木を抜けた時刻を `tout[v]` とする。ここでの時刻は、配列に書き込んだ頂点の個数である。頂点に入るときに一度だけ書き込み、戻るときには書き込まない。

DFSの訪問順に頂点値を配列へ並べると、頂点 $v$ の部分木は必ず

```text
[tin[v], tout[v])
```

という連続区間になる。深さ優先探索では、子孫をすべて訪ね終えるまで部分木の外へ出ないためである。

```cpp
vector<int> tin(n), tout(n);
vector<long long> euler_values;

void dfs(int v, int parent) {
    tin[v] = static_cast<int>(euler_values.size());
    euler_values.push_back(value[v]);

    for (int to : graph[v]) {
        if (to == parent) continue;
        dfs(to, v);
    }

    tout[v] = static_cast<int>(euler_values.size());
}
```

その後、

```cpp
CompressedWaveletMatrix<long long> wm(euler_values);
long long answer = wm.kth_largest(tin[v], tout[v], k);
```

とできる。入力の $K$ が1-basedなら、`k = K - 1` に直す。

AtCoder ABC239 E `Subtree K-th Max` はこの帰着を確認できる。ただし同問題では $K\le20$ という強い制約があり、各部分木に上位20個だけを持たせる簡単な解法もある。Wavelet Matrixが常に最短実装とは限らないことも重要である。

---

### パターン10　木のパスクエリとHLD

#### 問題の形

頂点 $u$ から $v$ までのパス上にある値について、個数や $k$ 番目を求める。

#### HLDによる変換

Heavy-Light Decompositionを使うと、1本のパスを、基底配列上の $O(\log N)$ 個の区間へ分解できる。この分解では、パス上の各頂点がちょうど一度だけ含まれるようにする。分割の境界にある頂点を二度含めると、その値を重複して数えてしまう。

個数や総和のように加法的なクエリなら、各区間への答えを足せばよい。

```text
path_count_less(u, v, x)
    = 各HLD区間のcount_lessの総和
```

#### $k$ 番目は区間ごとに別々に求めてはいけない

複数区間それぞれの $k$ 番目を求めても、全体の $k$ 番目にはならない。たとえば区間ごとの値が 1, 7 と 2, 6 のとき、それぞれで小さい方から2個目を取ると7と6になる。全体で欲しい2個目は2であり、どちらの答えにも現れない。

正しくは、各ビットで全区間の0側個数を合計し、全区間を同時に0側または1側へ写す。

1. 現在の各区間を0側と1側へ写す。
2. すべての0側個数を合計して $z$ とする。
3. $k < z$ なら、全区間をそれぞれ0側区間に置き換える。
4. そうでなければ、全区間を1側区間に置き換え、 $k\leftarrow k-z$ とする。

本稿の `kth_smallest_multi` がこの処理を行う。先ほどの例では、3ビットで表したときの最上位ビットが0の値は、各区間に1個ずつある。合計2個なので、全体で小さい方から2個目は0側にある。両方の区間を同時に0側へ移すと、残る値は1と2になる。

HLD区間数を $S=O(\log N)$ とすると、計算量は

$$O(SH)=O(\log N\log M)$$

となる。

なお順位や個数ではパス上の並び順は不要なので、HLD区間の向きをそろえる必要はない。文字列連結など順序依存の演算とは事情が異なる。

---

### パターン11　区間内の異なる値の個数

Wavelet Matrixには「異なる値の種類数」を直接返す基本操作はない。しかし、配列を別の配列へ変換すると1回のしきい値個数クエリになる。

#### 直前出現位置を作る

各位置 $i$ について、同じ値が直前に現れた位置を `prev[i]` とする。存在しなければ $-1$。

区間 `[l, r)` の中で、ある値の最初の出現だけを数えれば、異なる値の個数になる。

位置 $i$ が区間内でその値の最初の出現である条件は

$$\operatorname{prev}[i] < l$$

である。直前の出現位置が左端以上なら、それは同じ区間内のもっと前の位置なので、今の位置は最初ではない。反対に、直前の出現が左端より前なら、それ以降に同じ値はまだ現れていない。未出現を表す負の位置も、この条件に含まれる。

負数を避けるため

$$B_ {i}=\operatorname{prev}[i]+1$$

と置くと条件は

$$B_ {i} < l+1$$

になる。

したがって、答えは

```cpp
wm_of_prev.count_less(l, r, l + 1);
```

である。

#### 例

```text
A:       2  1  2  3  1
prev:   -1 -1  0 -1  1
B:       0  0  1  0  2
```

区間 `[1, 5)` の値は `1,2,3,1` で、異なる値は3種類。

`B[1..5) = 0,1,0,2` のうち `l + 1 = 2` 未満は3個なので一致する。たとえば添字2の値2は、配列全体では2回目でも、直前の出現位置が0なので区間内では初めてである。添字4の値1は添字1ですでに出ているので数えない。

この変換は、区間distinctクエリを2次元点数え上げとして見る方法でもある。

---

### パターン12　2つの順列・相対順位・交差数え上げ

#### 問題の形

2つの順列 $P,Q$ があり、

- $P$ 上の位置がある範囲に入る
- 同時に $Q$ 上の位置もある範囲に入る

要素数を求める。

#### 点群へ変換する

値 $v$ について、

$$x_ {v}=\operatorname{pos}_ {P}(v); y_ {v}=\operatorname{pos}_ {Q}(v)$$

という点を作る。一方の順列で何番目かが横座標、もう一方で何番目かが縦座標である。各値はどちらの順列にも一度ずつ現れるので、値一つにつき点が一つ決まる。

すると問題は、点 $(x_ {v},y_ {v})$ に対する矩形個数になる。 $x$ 順に並べ、 $y$ のWavelet Matrixを構築すればよい。

順列の共通部分、部分順列の対応、2つの並びにおける矩形条件などがこの形へ帰着する。

---

### パターン13　多数回現れる値・多数派候補の列挙

#### 問題の形

区間 `[l, r)` で、少なくとも $t$ 回現れる値をすべて求めたい。ここでは出現回数の下限は正の整数とする。

#### Trieノードを枝刈りする

Wavelet Matrixの探索中、現在ノードに含まれる対象要素数は `r - l` で分かる。一つの順位を求めるときとは違い、条件を満たし得る枝は両方とも調べる。

- `r - l < t` なら、その部分木のどの値も $t$ 回以上現れないので打ち切る。
- 葉まで到達し、個数が $t$ 以上なら、その値を出力する。

出力される値の個数は高々 $(r-l)/t$ 個である。同じ層で別々のノードにいる要素は重ならない。したがって、各層で探索を続けるノード数も、元の区間長を下限の回数で割った値を超えない。

多数派、つまり区間長の半分より多く現れる値なら候補は高々1個なので、非常に強く枝刈りできる。

#### 最頻値には注意

「最も頻度が高い値」を常に $O(H)$ で求められるわけではない。個数の大きいノードから優先的に展開する方法はあるが、最悪計算量は単純な順位・個数クエリほどきれいではない。

問題が区間modeを要求するなら、Mo's algorithm、平方分割、専用前処理なども比較する。

---

### パターン14　文字列のrank・select型クエリ

文字を整数へ変換すれば、文字列も整数列として扱える。

例えば、文字列 $S$ の `[l, r)` に文字 `c` が何回現れるかは

```cpp
wm.count_equal(l, r, code(c));
```

で求められる。

`rank(c, r)` は `[0, r)` の文字 `c` の出現回数である。これは元の文字列に対する操作である。第3章のように各層で1を数える操作と区別しよう。第8章の圧縮版でも、左端を0として完全一致の個数を問い合わせれば同じ結果が得られる。

「文字 `c` の $k$ 回目の出現位置」を求める操作が `select` である。ここでは最初の出現を1回目とする。まず、配列全体からその文字のビットを上からたどる。最後の区間にはその文字だけが元の出現順に並ぶので、指定した回数に対応する位置が分かる。回数が区間の長さを超えていれば、その出現は存在しない。

次に、安定分割を下の層から順に逆にたどる。0側の先頭から数えて何個目かが分かれば、分割前のビット列で同じ順番の0を探せばよい。1側なら、その層全体の0の個数を位置から引くと、1側の中での位置が分かる。その順番にある1を分割前のビット列から探す。

各ビット列に `select0` と `select1` を持たせ、これらが定数時間で使えるなら、元の添字まで $O(H)$ で戻れる。本稿の単純実装は `select` を持たない。

`rank` を使った位置二分探索なら実装できるが、1回の `select` が $O(H\log N)$ になる。具体的には、先頭からの出現回数が指定回数に初めて達する右端を探す。右端自身は区間に含まれないため、探していた文字の添字はその一つ手前になる。

---

### パターン15　キーは静的、重みだけ更新される

#### 問題の形

配列 $A_ {i}$ は変わらないが、各位置の重み $X_ {i}$ に点更新があり、

$$\sum_ {l\le i < r, a\le A_ {i} < b} X_ {i}$$

や最大値を求めたい。

#### なぜ標準Wavelet Matrixを拡張できるのか

$A_ {i}$ が変わらないなら、各要素が各層でどの位置へ移るかは構築時に固定される。

たとえば総和の場合、各層で分割した後の順に重みを並べ、その列の累積和をFenwick木で管理する。

- 点更新では、元の要素を各層の移動先までたどり、対応する位置に重みの差分を加える。
- 区間集約では、条件を満たす側へ写した区間の総和を、その移動先の並びに対応するFenwick木へ問い合わせる。

分割前の位置と分割後の位置を混同しないようにする。ここでは0側の区間が分割後に連続することを使っている。

加算ならFenwick木、最大値ならSegment Treeが候補である。

1回のWavelet Matrix探索で $O(H)$ 個の層内区間を扱い、各補助データ構造の操作が $O(\log N)$ なら、更新・クエリはおおむね

$$O(H\log N)$$

となる。

#### 2次元点の追加・削除

すべての追加候補座標が入力から事前に分かるなら、座標を先に列挙して構造を固定できる。たとえば各点を一つずつ登録して総和を求める場合、まだ存在しない点の重みを0にする。

- 点を追加するときは、その点の重みを0から本来の値へ更新する。
- 点を削除するときは、重みを本来の値から0へ更新する。

これは「座標は静的、重みだけ動的」に変換する典型的なオフライン化である。点の個数を求めるなら、存在する点の重みを1にすればよい。最大値を扱う場合は、負の値があり得ると0が答えに混ざるので、削除済みの点には最大値の計算に影響しない値を使う。

---

### パターン16　配列値そのものが更新される場合

標準的なWavelet Matrixは、構築時の安定分割結果を固定している。そのため $A_ {i}$ 自体を別の値へ変更すると、各層の並びが変わり、単純な点更新では済まない。たとえば第4章で先頭の値5を1にすると、最上位ビットの分割で1側から0側へ移る。境目も後続の要素の位置も変わるため、以前の位置に置いた重みだけを直す方法は使えない。

この場合の候補は問題条件によって異なる。

- Segment Tree of sorted vectorsと各ノードのFenwick木
- 平方分割し、各ブロックをソートして持つ
- Fenwick木またはSegment Treeの各ノードに平衡木を持つ
- オフライン処理
- 永続Segment Tree
- 動的Wavelet Matrixの専用実装

「Wavelet Matrixだから更新も速いはず」と思い込まず、**何が固定で何が更新されるか**を最初に確認する。

たとえば、各位置に入る値の候補が先に分かる場合は、位置と候補値を点と見て、古い点を削除し、新しい点を追加する形に変換できる。候補が分からない場合には、この事前列挙を前提にした方法は使えない。

---

## 12. 2次元矩形クエリの実装例

点 $(x_ {i},y_ {i})$ に対し、矩形

$$L\le x_ {i} < R; D\le y_ {i} < U$$

に入る点の個数を求めるクラスを示す。第8章の基本クラスと座標圧縮ラッパーを先に定義しておく。引数は横軸の左端、右端、縦軸の下端、上端の順で、各軸の下限が上限以下であることを前提とする。

```cpp
class RectangleCount {
public:
    explicit RectangleCount(vector<pair<long long, long long>> points) {
        sort(points.begin(), points.end());

        xs_.reserve(points.size());

        vector<long long> ys;
        ys.reserve(points.size());

        for (auto [x, y] : points) {
            xs_.push_back(x);
            ys.push_back(y);
        }

        wm_.build(ys);
    }

    int query(
        long long left,
        long long right,
        long long down,
        long long up
    ) const {
        int l = lower_bound(xs_.begin(), xs_.end(), left)
              - xs_.begin();

        int r = lower_bound(xs_.begin(), xs_.end(), right)
              - xs_.begin();

        return wm_.range_freq(l, r, down, up);
    }

private:
    vector<long long> xs_;
    CompressedWaveletMatrix<long long> wm_;
};
```

### 12.1 境界の確認

すべて半開区間で統一する。

- $x=R$ の点は含まない。
- $y=U$ の点は含まない。
- $x=L$ と $y=D$ は含む。

たとえば第5章の配列を、横座標が添字、縦座標が値の8点とみなす。横を1以上7未満、縦を2以上7未満に絞ると、元の添字3, 4, 5, 6の4点が残る。添字2の値7は上辺にあるので含まれない。これは5.3節と同じ問いである。

閉区間 `[L, R]` を求めたい場合、整数値だからと安易に `R + 1` とするとオーバーフローの危険がある。`upper_bound` を使うAPIを用意するか、問題の値域を確認する。

---

## 13. 「個数・総和」以外の集約を付ける

Wavelet Matrixの本体は、値のBinary Trie上で、クエリ区間に対応するノードを特定する役割を担う。各ノードに相当する層内区間へ別のデータ構造を組み合わせると、総和以外にも拡張できる。

### 13.1 値範囲は $O(H)$ 個のTrieノードへ分解できる

`x` 未満の値を数える探索では、しきい値のビットが1のたびに0側部分木全体を答えへ加えた。

これは、値範囲 `[0, x)` を互いに交わらない $O(H)$ 個のBinary Trieノードへ分解していると見なせる。

同様に `[a, b)` も $O(H)$ 個程度のノードへ分解できる。

一つのノードが表す値の範囲は、上位ビットを固定して残りの桁を自由に動かせる範囲である。たとえば3ビットで先頭が0なら、値は0から3までに限られる。次の規則で根からたどってみよう。

1. 求める値範囲と重ならないノードは捨てる。
2. 完全に含まれるノードは、その時点の区間を丸ごと採用して、下には進まない。
3. 一部だけが重なるノードは、両方の子へ区間を写して調べる。

同じ深さでは、それぞれのノードが担当する値の範囲は重ならない。一部だけが重なるのは、求める範囲の左端か右端をまたぐノードだけで、各層で高々二つである。したがって、各層で新たに調べる子の数は定数に抑えられ、採用するノード数の合計も層数に比例する範囲に収まる。

個数や総和は引き算できるため、

```text
prefix(b) - prefix(a)
```

で簡単に求められる。一方、最大値や最小値には引き算がないため、`max_less(b) - max_less(a)` のようなことはできない。

その場合は `[a, b)` を表すノード区間を直接列挙し、各区間の集約値を合成する。

### 13.2 各層にSegment Treeを持つ

キーを $A_ {i}$、別の値を $X_ {i}$ とし、

$$\max_ {l\le i < r, a\le A_ {i} < b} X_ {i}$$

を求めたいとする。

各層で、Wavelet Matrixと同じ並びに $X_ {i}$ を安定分割する。その並びに対してSegment Treeを構築する。最後の分割後の並びも用意しておくと、値を一つに絞り切った場合も同じ方法で処理できる。

クエリでは値範囲を $O(H)$ 個の層内区間へ分解し、それぞれの区間最大値を問い合わせて `max` を取る。

Segment Treeの1回の区間クエリが $O(\log N)$ なら、全体は

$$O(H\log N)$$

である。

配列が静的で最大値だけ必要なら、Segment Treeの代わりにSparse Tableなども考えられる。ただし全層に作るため、メモリは慎重に見積もる。

### 13.3 どの代数的性質が必要か

競技プログラミングでは次の区別が実装方針に影響する。

- 個数・総和では差分を取れるため、`prefix(b) - prefix(a)` が使える。
- 最大・最小・GCDでは差分を取れないが、互いに重ならないノード区間を列挙して合成できる。
- 更新付き総和では各層にFenwick木を置ける。
- 更新付き最大では各層にSegment Treeを置ける。

「Wavelet Matrixに何を追加すればよいか」は、値範囲を表す層内区間に対して、必要な集約をどのデータ構造で処理するかという問題である。

---

## 14. 省メモリな `rank` 用Bit Vector

基本実装では、各層に長さ $N+1$ の `int` 累積和を保存した。より本格的には0/1列を64ビット単位で詰める。

以下は最小限の例である。長さを指定して作り、1の位置にビットを立ててから、ブロックごとの累積個数を構築する。問い合わせでは、先頭から読み終えたブロックの個数と、次のブロックで読むビット数を分けて考える。

```cpp
class BitVector {
public:
    BitVector() = default;

    explicit BitVector(int n)
        : n_(n),
          bits_((n + 63) / 64, 0),
          block_prefix_(bits_.size() + 1, 0) {}

    void set(int i) {
        bits_[i >> 6] |= uint64_t{1} << (i & 63);
    }

    void build() {
        for (int b = 0; b < static_cast<int>(bits_.size()); ++b) {
            block_prefix_[b + 1]
                = block_prefix_[b] + popcount(bits_[b]);
        }
    }

    // [0, r)にある1の個数。
    int rank1(int r) const {
        assert(0 <= r && r <= n_);

        int block = r >> 6;
        int offset = r & 63;

        int answer = block_prefix_[block];

        if (offset != 0) {
            uint64_t mask = (uint64_t{1} << offset) - 1;
            answer += popcount(bits_[block] & mask);
        }

        return answer;
    }

    int rank0(int r) const {
        return r - rank1(r);
    }

private:
    int n_ = 0;
    vector<uint64_t> bits_;
    vector<int> block_prefix_;
};
```

たとえば先頭から64個を数えるなら、ちょうど1ブロック分の累積個数を読むだけでよい。次のブロックから読むビット数は0である。配列長が64の倍数で末尾まで数えるとき、次のブロックは存在しない。このときビット列にアクセスしないように、コードではブロック内の位置が0かどうかを先に調べている。

Wavelet Matrix側では、

```cpp
pref1_[level][p]
```

を

```cpp
bit_vector_[level].rank1(p)
```

へ置き換える。

64個のビットを1個の `uint64_t` に詰め、ブロック先頭までの累積個数だけを `int` で持つため、全位置に `int` を置く版より大幅に省メモリになる。`popcount` は現代的なCPUとコンパイラで非常に高速に処理されることが多い。

最初からこの版だけを読むと、Wavelet Matrix本体とBit Vector最適化が混ざって理解しづらい。まず累積和版を理解し、その後に差し替えるのがよい。

---

## 15. 他のデータ構造との比較

Wavelet Matrixは強力だが、どの問題でも最適とは限らない。表では、オフラインの2手法は配列長とクエリ数の和を使って全クエリをまとめた時間を示す。ほかの手法は代表的な1回の問い合わせ時間を示す。

| 手法 | 得意な処理 | 代表計算量 | 更新 | 特徴 |
|---|---|---:|:---:|---|
| Wavelet Matrix | 静的部分配列の順位・値範囲個数 | $O(\log M)$ | 基本は不可 | 多機能、2次元化しやすい |
| 永続Segment Tree | 部分配列の順位・個数 | $O(\log M)$ | 版追加型 | prefix版の差で扱う |
| Merge Sort Tree | 値範囲個数 | $O(\log^2 N)$ | 基本は不可 | 発想と実装が比較的単純 |
| オフラインFenwick木 | しきい値個数・総和 | 全体 $O((N+Q)\log N)$ | オフライン | クエリを値順に処理できる場合に簡潔 |
| Mo's algorithm | 区間頻度など複雑な統計 | おおむね $O((N+Q)\sqrt N)$ | オフライン | 追加・削除が軽い統計に強い |
| 通常のSegment Tree | 区間和・最小・最大 | $O(\log N)$ | 可 | 値条件付き選別は苦手 |
| 平方分割 + 各ブロックソート | 更新と値範囲個数 | おおむね $O(\sqrt N\log N)$ | 可 | 実装と性能の折衷 |

### 15.1 永続Segment Treeとの違い

配列の先頭 $i$ 個を入れたSegment Treeの根を `root[i]` とし、`root[r] - root[l]` の差として `[l, r)` の頻度分布を扱う方法がある。ここで引くのは、二つの根から同じ値範囲へ進んだ先に記録された個数である。右端の直前までに入れた分から左端より前に入れた分を引けば、求める区間内の個数だけが残る。

Wavelet Matrixと同様に、順位・個数を $O(\log M)$ で処理できる。

永続Segment Treeは、次のような場合に使いやすい。

- すでに永続データ構造に慣れている。
- 時系列の版そのものを扱いたい。
- prefix差という見方が問題に自然に合う。

Wavelet Matrixは、次のような場合に使いやすい。

- `access`, `rank`, `kth`, `range_freq`, 近傍、XORなどを同じ構造で扱いたい。
- 2次元矩形へ自然に拡張したい。
- 配列ベースでキャッシュ効率のよい実装を使いたい。

### 15.2 Merge Sort Treeとの違い

Segment Treeの各ノードに、その区間の値をソートして保存する。

`[l, r)` を $O(\log N)$ 個のノードに分解し、各ノードで二分探索するため、値範囲個数は $O(\log^2 N)$ になる。

単に「いくつかのしきい値個数クエリを通したい」だけなら、Merge Sort Treeの方が実装しやすい場合がある。一方、 $k$ 番目や多数の派生操作まで必要ならWavelet Matrixが有利になりやすい。

### 15.3 オフラインFenwick木との違い

すべてのクエリが事前に分かり、`A_i <= x` の個数や総和だけを求めるなら、要素とクエリを $x$ 順にソートしてFenwick木へ追加する手法が簡潔で速い。

しかし、前の答えによって次のクエリが復号される問題では、クエリを事前に並べ替えられない。Wavelet Matrixは構築後のオンラインクエリに答えられる。

### 15.4 選択の目安

次の条件がそろうほどWavelet Matrixが有力になる。

1. 配列または点集合のキーが静的。
2. クエリが多数ある。
3. 添字範囲と値条件を同時に扱う。
4. $k$ 番目、中央値、値範囲個数、近傍のいずれかが必要。
5. オンラインで答える必要がある。

---

## 16. 問題文からWavelet Matrixを見抜くチェックリスト

次の語句を見たら候補に入れる。

- 「区間 `[L, R]` の中で小さい方から $K$ 番目」
- 「部分配列の中央値」
- 「区間内で $X$ 以下はいくつ」
- 「値が $A$ 以上 $B$ 未満のものだけ」
- 「区間内で $X$ に最も近い値」
- 「条件を満たす要素の総和」
- 「点群の長方形内」
- 「部分木内の $K$ 番目」
- 「同じ配列に大量のオンラインクエリ」

さらに、問題を次の2軸に分けてみる。

```text
横軸: 元の位置、時刻、x座標、Euler Tour順
縦軸: 値、y座標、順位を決めるキー
```

クエリが横軸の区間と縦軸の条件を同時に指定しているなら、Wavelet Matrixの構造とよく一致する。

逆に、配列値が頻繁に変更される、区間順序そのものが重要、区間modeだけが必要、といった場合は別手法を検討する。

---

## 17. 実装で起きやすい誤り

### 17.1 `[l, r)` と `[l, r]` の混同

内部APIを半開区間に統一する。

問題文が1-based閉区間 `[L, R]` なら、通常は

```cpp
int l = L - 1;
int r = R;
```

へ変換する。右端は、1から数えた位置を0から数え直すと一つ小さくなり、閉区間の最後の要素を含めるために一つ進めると元の数に戻る。

### 17.2 $k$ の0-basedと1-based

問題文の「小さい方から1番目」は、`kth_smallest` では `k = 0`。

```cpp
answer = wm.kth_smallest(l, r, K - 1);
```

### 17.3 `rank1(p)` の範囲

`rank1(p)` は `[0, p)` にある1の個数である。位置 $p$ 自身は含まない。

位置の要素まで含めると、そのビットが1のときに1の個数を一つ多く数える。その結果、0側と1側のどちらの端点もずれ得る。

### 17.4 安定分割でない

0と1に分けるだけでは不十分で、各グループ内の相対順序を保つ必要がある。

### 17.5 下位ビットから処理する

Binary Trieによる数値の大小比較は、最上位の異なるビットで決まる。順位・しきい値探索では最上位ビットから処理する。

### 17.6 層ごとの `mid` を取り違える

0の総数は層ごとに異なり得る。`zero_count_[level]` を各層に保存する。

### 17.7 最終層をソート済みだと思う

最終層の並びを直接参照して順位を返してはいけない。探索中に答えのビットを復元する。

### 17.8 座標圧縮後にXORする

通常の順序は保存されるが、ビット演算の意味は保存されない。

### 17.9 ビット数が足りない

生値版で `levels = H` とする場合、すべての配列値とXORマスクが $2^H$ 未満である必要がある。

### 17.10 符号付き右シフトに依存する

負数の右シフトや最上位ビット操作は、意図が分かりにくくバグになりやすい。生ビット版では符号なし型を使う。

### 17.11 `< x` と `<= x` の混同

本稿の基本APIは厳密な `< upper` である。問題文の「以下」「未満」を必ず確認する。

### 17.12 `x + 1` のオーバーフロー

`<= x` を `< x + 1` に直すとき、型の最大値ではオーバーフローする。`upper_bound` ベースのAPIが安全である。

### 17.13 総和のオーバーフロー

個々の値が `long long` に収まっても、総和や `値 × 個数` が収まるとは限らない。

### 17.14 キーと重みを別々に並べ替える

総和拡張では、キーを安定分割するとき、対応する重みもまったく同じ移動先へ送る。

### 17.15 静的構造であることを忘れる

重みだけの更新と、キー $A_ {i}$ 自体の更新は別物である。後者は標準実装では処理できない。

### 17.16 存在しない直前値・直後値

番兵として適当な巨大値を返すより、`optional` で不存在を表す方が安全である。

### 17.17 メモリを見積もらない

総和、Segment Tree、Fenwick木などを全層に追加すると、 $N\times H$ にさらに係数が付く。時間制限だけでなくメモリ制限も確認する。

---

## 18. テスト方法

Wavelet Matrixは、端点・順位・ビット数のバグが入りやすい。サンプルだけでなく、ナイーブ解とのランダム比較を行うと安全である。

### 18.1 手計算例による固定テスト

テストを実行するには、8.1節の二つのクラス、9.5節の総和クラス、以下の固定テスト、ランダム比較テスト、実行用関数の順につなげる。8.4節の提出用の実行例は別のプログラムとして使う。

```cpp
void fixed_test() {
    vector<long long> a = {5, 1, 7, 3, 2, 6, 4, 1};

    CompressedWaveletMatrix<long long> wm(a);
    WaveletMatrixSum swm(a);

    for (int i = 0; i < static_cast<int>(a.size()); ++i) {
        assert(wm.access(i) == a[i]);
    }

    // [1, 7) = 1, 7, 3, 2, 6, 4
    assert(wm.kth_smallest(1, 7, 0) == 1);
    assert(wm.kth_smallest(1, 7, 3) == 4);
    assert(wm.kth_largest(1, 7, 0) == 7);

    assert(wm.count_less(1, 7, 5) == 4);
    assert(wm.count_equal(1, 7, 1) == 1);
    assert(wm.range_freq(1, 7, 2, 7) == 4);

    assert(wm.prev_value(1, 7, 5) == optional<long long>(4));
    assert(wm.next_value(1, 7, 5) == optional<long long>(6));

    assert(swm.sum_less(1, 7, 5) == 10);
    assert(swm.range_sum(1, 7, 2, 7) == 15);
    assert(swm.sum_k_smallest(1, 7, 4) == 10);
    assert(swm.sum_k_largest(1, 7, 2) == 13);
}
```

### 18.2 ランダム比較テスト

次のテストは、小さな配列を多数生成し、毎回ソートや全探索で得た答えと比較する。前半では負数や重複を含む配列のすべての空でない区間を調べる。後半では非負整数に対して、各マスクでXORした後に並べ替えた結果と照合する。

```cpp
void random_test() {
    mt19937 rng(0);

    for (int tc = 0; tc < 500; ++tc) {
        int n = static_cast<int>(rng() % 20) + 1;

        vector<long long> a(n);
        for (long long& x : a) {
            x = static_cast<int>(rng() % 21) - 10;
        }

        CompressedWaveletMatrix<long long> wm(a);
        WaveletMatrixSum swm(a);

        for (int l = 0; l < n; ++l) {
            for (int r = l + 1; r <= n; ++r) {
                vector<long long> sorted(
                    a.begin() + l,
                    a.begin() + r
                );
                sort(sorted.begin(), sorted.end());

                for (int k = 0; k < r - l; ++k) {
                    assert(
                        wm.kth_smallest(l, r, k) == sorted[k]
                    );
                    assert(
                        wm.kth_largest(l, r, k)
                        == sorted[(r - l - 1) - k]
                    );
                }

                vector<long long> prefix(sorted.size() + 1, 0);
                for (int i = 0; i < static_cast<int>(sorted.size()); ++i) {
                    prefix[i + 1] = prefix[i] + sorted[i];
                }

                for (int k = 0; k <= r - l; ++k) {
                    assert(
                        swm.sum_k_smallest(l, r, k) == prefix[k]
                    );
                    assert(
                        swm.sum_k_largest(l, r, k)
                        == prefix.back() - prefix[sorted.size() - k]
                    );
                }

                for (long long x = -12; x <= 12; ++x) {
                    int expected_less = 0;
                    int expected_equal = 0;
                    long long expected_sum_less = 0;

                    optional<long long> expected_prev;
                    optional<long long> expected_next;

                    for (long long v : sorted) {
                        if (v < x) {
                            ++expected_less;
                            expected_sum_less += v;
                            expected_prev = v;
                        }

                        if (v == x) {
                            ++expected_equal;
                        }

                        if (!expected_next && v >= x) {
                            expected_next = v;
                        }
                    }

                    assert(
                        wm.count_less(l, r, x) == expected_less
                    );
                    assert(
                        wm.count_equal(l, r, x) == expected_equal
                    );
                    assert(
                        swm.sum_less(l, r, x) == expected_sum_less
                    );
                    assert(
                        wm.prev_value(l, r, x) == expected_prev
                    );
                    assert(
                        wm.next_value(l, r, x) == expected_next
                    );
                }
            }
        }
    }

    // XOR版は生の非負整数で別に確認する。
    for (int tc = 0; tc < 500; ++tc) {
        int n = static_cast<int>(rng() % 20) + 1;

        vector<uint32_t> a(n);
        for (uint32_t& x : a) x = rng() % 64;

        RawWaveletMatrix wm(a, 6);

        for (int l = 0; l < n; ++l) {
            for (int r = l + 1; r <= n; ++r) {
                for (uint32_t mask = 0; mask < 64; ++mask) {
                    vector<uint32_t> expected;

                    for (int i = l; i < r; ++i) {
                        expected.push_back(a[i] ^ mask);
                    }

                    sort(expected.begin(), expected.end());

                    for (int k = 0; k < r - l; ++k) {
                        assert(
                            wm.kth_smallest_xor(l, r, k, mask)
                            == expected[k]
                        );
                    }
                }
            }
        }
    }
}
```

実行用の `main` は次のようにする。

```cpp
int main() {
    fixed_test();
    random_test();
    cerr << "all tests passed\n";
}
```

最適化の有無にかかわらず `assert` を有効にした状態で確認する。提出時にテストコードを削除する。

本稿に掲載した基本クラス・総和クラス・固定テスト・ランダム比較テストは、Markdown中のコードをそのまま結合し、次の条件でコンパイル・実行して `all tests passed` になることを確認している。

```bash
g++ -std=c++20 -O2 -Wall -Wextra -Wshadow -pedantic test.cpp
```

### 18.3 最低限確認したい境界ケース

- 長さ1の配列
- 全要素が同じ
- 値0だけの配列
- 値がすべて異なる
- 最小値・最大値をしきい値にする
- `l = 0`、`r = N`
- `k = 0`、`k = r - l - 1`
- 直前値または直後値が存在しない
- 負数を含む座標圧縮版
- XORマスク0
- XORマスクの最上位ビットが1

---

## 19. 段階的な学習手順

一度にすべて実装しようとすると、Wavelet Matrix本体と応用が混ざる。次の順で確認すると理解しやすい。

### 段階1　1層だけ手で作る

配列のあるビットについて、

- 0/1列
- 1の累積和
- 0側と1側への安定分割
- `[l, r)` の写し先

を紙で計算する。

### 段階2　全層を作り `access` を実装する

元の各 $A_ {i}$ が復元できれば、層の並べ替えと位置写像の基本が正しい可能性が高い。

### 段階3　`kth_smallest` を実装する

各層で0側個数を見て、 $k$ を更新する。

### 段階4　`count_less` を実装する

しきい値の現在ビットが1のときだけ、0側全体を答えへ加える。

### 段階5　派生操作を作る

- `range_freq`
- `kth_largest`
- `prev_value`
- `next_value`

を基本操作の組合せで作る。

### 段階6　座標圧縮を被せる

負数や大きな値を扱い、元の値へ戻せることを確認する。

### 段階7　総和を追加する

`count_less` の「0側個数を加える」を「0側総和も加える」へ拡張する。

### 段階8　2次元・木へ帰着する

新しいWavelet Matrixを書くのではなく、問題を1次元配列の区間へ変換する練習をする。

---

## 20. 練習問題と読み進める順序

### 基礎　まずAPIを1つずつ確かめる

1. [Library Checker: Range Kth Smallest](https://judge.yosupo.jp/problem/range_kth_smallest)
   - `kth_smallest` をそのまま使う。
   - 最初の動作確認に最適。

2. [AtCoder Algorithm Lectures: Wavelet Matrix 基礎](https://info.atcoder.jp/entry/algorithm_lectures/wavelet_matrix_basic)
   - Binary Trieとの関係、層内区間の写像、rank用Bit Vectorを公式資料で確認できる。

3. [AtCoder Live: Wavelet Matrix 基礎](https://www.youtube.com/watch?v=Rfz2ZGRcqos)
   - 本稿を読んだ後に見ると、図と説明の対応を取りやすい。

### 値範囲・近傍・中央値

4. [yukicoder No.1332: Range Nearest Query](https://yukicoder.me/problems/no/1332)
   - `count_less` と `kth_smallest` を組み合わせ、区間内で $x$ に最も近い値を探す。

5. [yukicoder No.924: 紲星](https://yukicoder.me/problems/no/924)
   - 区間中央値を求め、中央値からの絶対値差の総和を計算する。
   - 順位クエリと総和拡張を一緒に練習できる。

6. [AtCoder ARC214 E: Swap K times](https://atcoder.jp/contests/arc214/tasks/arc214_e)
   - 解法を整理すると、区間内で値が `[a, b)` に入る要素数を数える処理が現れる発展例。

### 総和・総和を使った探索

7. [AtCoder ABC339 G: Smaller Sum](https://atcoder.jp/contests/abc339/tasks/abc339_g)
   - 添字区間と値上限を同時に指定した総和。
   - クエリがオンラインなので、オフラインFenwick木との差も意識できる。

8. [yukicoder No.2065: Sum of Min](https://yukicoder.me/problems/no/2065)
   - $A_ {i} < x$ の部分は実値の総和、 $A_ {i}\ge x$ の部分は個数と $x$ の積に分ける。
   - `count_less` と `sum_less` の典型的な組合せである。

9. [AtCoder ABC467 G: Many Sweets Problem](https://atcoder.jp/contests/abc467/tasks/abc467_g)
   - 総和を判定材料にし、Wavelet Matrix上でしきい値を探索する発展例。

10. [JOI Open Contest 2025 B: くじ引き](https://atcoder.jp/contests/joiopen2025/tasks/joiopen2025_b)
    - 総和に関する探索への問題の帰着自体も非自明な上級問題。

11. [AtCoder Algorithm Lectures: Wavelet Matrix 発展](https://info.atcoder.jp/entry/algorithm_lectures/wavelet_matrix_advanced)
    - XOR、総和、一般の集約、重み更新、2次元矩形、総和に関する探索を公式資料で確認できる。

12. [AtCoder Live: Wavelet Matrix 発展](https://www.youtube.com/watch?v=NcqOFA9FVls)
    - 基本実装を理解した後の応用整理に向く。

### 2次元点群・順列・動的重み

13. [Codeforces 323C: Two permutations](https://codeforces.com/problemset/problem/323/C)
    - 一方の順列での位置を横軸、もう一方での位置を縦軸とみなす。
    - 2次元矩形内の点数へ変換する典型。

14. [Library Checker: Rectangle Sum](https://judge.yosupo.jp/problem/rectangle_sum)
    - $x$ でソートし、 $y$ をWavelet Matrixへ入れる静的矩形総和。

15. [Library Checker: Point Add Rectangle Sum](https://judge.yosupo.jp/problem/point_add_rectangle_sum)
    - 座標は固定し、各層の補助構造で重みを更新する発展形。

16. [AtCoder ABC266 Ex: Snuke Panic (2D)](https://atcoder.jp/contests/abc266/tasks/abc266_h)
    - DP高速化の途中に2次元矩形最大値クエリが現れる上級例。
    - Wavelet Matrixへ何を載せるかだけでなく、元問題から矩形クエリを導く練習になる。

### 木

17. [AtCoder ABC239 E: Subtree K-th Max](https://atcoder.jp/contests/abc239/tasks/abc239_e)
    - Euler Tourで部分木を区間化し、降順 $K$ 番目を求める。
    - この問題では $K\le20$ なので、各部分木の上位20個だけを保持する簡単な解法もある。制約に合う最小の手法を選ぶ練習にもなる。

### 推奨順

最初は 1 → 4 → 7 → 5 → 14 の順がよい。これで、順位、近傍、条件付き総和、中央値、2次元化を一通り経験できる。その後、必要に応じて動的重み、総和探索、木、DP高速化へ進む。

---

## 21. 最後のまとめ

ここまでの流れを、構築、探索、応用の順に振り返ろう。

1. 数値の大小を最上位ビットからのBinary Trie探索として考える。
2. 各層で、現在ビットが0の要素と1の要素へ安定分割する。
3. 各層の0/1列に対する `rank1` を保存する。
4. `[l, r)` の0側を `[l-rank1(l), r-rank1(r))` へ写す。
5. 1側の両端は、現在の層で左端・右端の手前までにある1をそれぞれ数え、そこにその層全体の0の個数 `mid` を足して求める。
6. この写像を使い、任意の部分配列に対応するBinary Trieを仮想的に下る。
7. 0側個数を見れば順位が求まり、しきい値のビットを見れば未満個数が求まる。
8. 個数の代わりに総和や別の集約を持たせれば、応用範囲が広がる。
9. 一方の座標をソートしたり、Euler TourやHLDを使ったりすると、2次元点群や木の問題も配列区間へ帰着できる。

特に覚えるべき写像は次の4式である。

```cpp
int ones_l = rank1(l);
int ones_r = rank1(r);

int zero_l = l - ones_l;
int zero_r = r - ones_r;
int one_l  = mid + ones_l;
int one_r  = mid + ones_r;
```

第5章の最初の分割を思い出そう。左端の手前にある1は1個、右端の手前にある1は4個、層全体の0は4個だった。だから1側では位置5から位置8の直前までに、7, 6, 4が並ぶ。各端点を「その側で先に並ぶ要素の数」と「その側の開始位置」に分けて考えれば、四つの式を自分で導ける。

---

## 参考資料

- [AtCoder Algorithm Lectures: Wavelet Matrix 基礎](https://info.atcoder.jp/entry/algorithm_lectures/wavelet_matrix_basic)
- [AtCoder Algorithm Lectures: Wavelet Matrix 発展](https://info.atcoder.jp/entry/algorithm_lectures/wavelet_matrix_advanced)
- [AtCoder Live: Wavelet Matrix 基礎](https://www.youtube.com/watch?v=Rfz2ZGRcqos)
- [AtCoder Live: Wavelet Matrix 発展](https://www.youtube.com/watch?v=NcqOFA9FVls)
- Francisco Claude, Gonzalo Navarro, Alberto Ordóñez, [Efficient Compressed Wavelet Trees over Large Alphabets](https://arxiv.org/abs/1405.1220), 2014. Journal version: *The Wavelet Matrix: An Efficient Wavelet Tree for Large Alphabets*, Information Systems 47, 2015.
- [Library Checker: Range Kth Smallest](https://judge.yosupo.jp/problem/range_kth_smallest)
- [Library Checker: Rectangle Sum](https://judge.yosupo.jp/problem/rectangle_sum)
- [Library Checker: Point Add Rectangle Sum](https://judge.yosupo.jp/problem/point_add_rectangle_sum)
