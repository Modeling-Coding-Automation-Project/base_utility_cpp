# Base Utility の概要

このドキュメントでは、`base_utility/base_utility.hpp` に実装されている共通ユーティリティ機能を、利用目的と責務の観点から整理して説明します。

## 1. このライブラリの役割

`Base::Utility` 名前空間に定義された機能は、主に次のような処理を安全かつ簡潔に行うための補助機能です。

- 数値のゼロ除算対策
- 変数の入れ替えと符号判定
- `std::vector` / `std::array` のコピー
- 部分コピー
- ソート（非再帰のイントロソート）

このヘッダーは「汎用的な配列・ベクトル連携の補助ユーティリティ」を目的としており、特定のアプリケーションではなく、他のC++コードから再利用しやすい形で構成されています。

## 2. 主要機能の一覧

| 機能 | 目的 | 代表関数 | 主な利用シーン |
|---|---|---|---|
| ゼロ除算回避 | 分母が極端に小さい場合でも危険な値を避ける | `avoid_zero_divide` | 数値計算、制御、補正処理 |
| 近似ゼロ判定 | ほぼゼロとみなす範囲を判定する | `near_zero` | 誤差判定、閾値処理 |
| 値交換 | 2つの変数の内容を交換する | `swap_value` | ソート、並び替え、データ交換 |
| 符号判定 | 正負の判定を簡単に行う | `sign` | 方向判定、補正計算 |
| フルコピー | 配列/ベクトル全体をコピーする | `copy(...)` | バッファ転送、データ初期化 |
| 部分コピー | 一部だけを別の位置へコピーする | `copy<Source_Start, Copy_Size, ...>` | バッファ構築、データ分割 |
| ソート | 与えられた配列/ベクトルを昇順で並べ替える | `sort(...)` | 整列、探索前処理 |

## 3. 構造のイメージ

```mermaid
flowchart TD
    A[Base::Utility] --> B[数値補助]
    A --> C[コピー処理]
    A --> D[ソート処理]

    B --> B1[avoid_zero_divide]
    B --> B2[near_zero]
    B --> B3[sign]
    B --> B4[swap_value]

    C --> C1[std::vector 全体コピー]
    C --> C2[std::vector 部分コピー]
    C --> C3[std::array 全体コピー]
    C --> C4[std::array 部分コピー]

    D --> D1[partition_for_sort]
    D --> D2[quick_sort]
    D --> D3[sort]
```

## 4. 数値補助機能

### 4.1 `avoid_zero_divide`

```cpp
template <typename T>
inline T avoid_zero_divide(T in, T division_min)
```

この関数は、分母の絶対値が極端に小さい場合に発生しやすいゼロ除算や数値不安定を防ぐために使います。

動作の考え方は次の通りです。

- 入力値 `in` が `division_min` より小さい
- かつ非負なら、最低でも `division_min` に補正する
- かつ負であり、`-division_min` より大きいなら `-division_min` に補正する
- そうでない場合はそのまま返す

例として、`division_min = 1e-6` の場合、`0.0` は `1e-6` に補正されます。これにより、後続で割り算を行うときにゼロ割りを避けられます。

### 4.2 `near_zero`

```cpp
template <typename T>
inline bool near_zero(T in, T division_min)
```

この関数は「ほぼゼロ」と見なされるかを判定します。具体的には、

- 0 以上で、`division_min` 未満
- または負で、`-division_min` より大きい

といった範囲をゼロに近いとみなし、`true` を返します。

これは、数値計算で微小値を許容範囲として扱う際に便利です。

### 4.3 `sign`

```cpp
template <typename T>
inline T sign(T x)
```

`x >= 0` なら `1` を、`x < 0` なら `-1` を返します。符号付きの値に対する簡単な符号判定として使えます。

### 4.4 `swap_value`

```cpp
template <typename T>
inline void swap_value(T &in_1, T &in_2)
```

2つの変数の内容を入れ替えます。バッファ内のデータ交換などに使用できます。

## 5. コピー機能

このヘッダーには `std::vector` と `std::array` の両方に対するコピー機能が用意されています。

### 5.1 ベクトル全体のコピー

```cpp
template <typename T, std::size_t N>
inline void copy(const std::vector<T> &source, std::vector<T> &destination)
```

これは `source` の要素を `destination` に順番にコピーします。

- `N` はコピーしたい要素数
- `destination` は事前に十分なサイズを確保しておく前提
- コピー方式はコンパイル時マクロで切り替え可能

### 5.2 配列全体のコピー

```cpp
template <typename T, std::size_t N>
inline void copy(const std::array<T, N> &source,
                 std::array<T, N> &destination)
```

`std::array` に対する全体コピーです。`std::vector` と同様に、同じサイズの配列同士をまとめて複製します。

### 5.3 部分コピー

```cpp
template <typename T, std::size_t Source_Start, std::size_t Copy_Size,
          std::size_t Destination_Start, std::size_t Source_Size,
          std::size_t Destination_Size>
inline void copy(const std::vector<T> &source, std::vector<T> &destination)
```

または

```cpp
template <typename T, std::size_t Source_Start, std::size_t Copy_Size,
          std::size_t Destination_Start, std::size_t Source_Size,
          std::size_t Destination_Size>
inline void copy(const std::array<T, Source_Size> &source,
                 std::array<T, Destination_Size> &destination)
```

これは、ある区間を別の位置へコピーするための機能です。

- `Source_Start` : 元データの開始位置
- `Copy_Size` : 何個コピーするか
- `Destination_Start` : コピー先の開始位置

例:

```cpp
std::array<int, 5> src = {10, 20, 30, 40, 50};
std::array<int, 5> dst = {0, 0, 0, 0, 0};

Base::Utility::copy<1, 3, 2, 5, 5>(src, dst);
// dst = {0, 0, 20, 30, 40}
```

このように、連続した要素を任意の位置へ再配置できます。

## 6. ソート機能

### 6.1 固定長の `sort`

`base_utility.hpp` をインクルードすると、内部実装の `base_utility_sort.hpp` も読み込まれます。どちらのコンテナも `operator<` に従ってその場で昇順に整列します。同じ順位の要素の順序は保証しません。

```cpp
#include "base_utility.hpp"

void sort_samples(std::vector<int> &samples) {
  std::array<int, 5> a = {{5, 3, 4, 1, 2}};
  Base::Utility::sort(a);
  Base::Utility::sort<int, 5>(samples); // samples.size() == 5 の場合に整列
}
```

- `std::array<T, N>` では型から長さを取得します。空配列と 1 要素の配列は変更しません。
- `std::vector<T>` の型には要素数が含まれないため、組み込み用途では `sort<T, N>(v)` を推奨します。`v.size() != N` の場合は何も変更しません。従来の `sort(v)` は実際の長さを使います。
- ソート中にコンテナのサイズや容量を変更せず、追加のヒープ領域を確保しません。ベクトルの領域は呼び出し前に用意してください。初期化を含めてヒープを使えない環境では `std::array` を使用してください。
- 比較には狭義弱順序が必要です。浮動小数点の NaN は事前に処理してください。ユーザー定義型はムーブ構築、ムーブ代入と交換が可能で、比較やこれらの操作自体が例外や動的確保を伴わないものを使用してください。

### 6.2 アルゴリズムと作業領域

長さ 2～8 の固定長入力は比較交換の順序を C++11 のパック展開で確定します。20 要素未満の区間には挿入ソートを使い、数値型で 8 要素以上なら先頭 8 要素を比較交換で先に整列します。`std::vector<bool>` では false の個数を数えて区間を書き戻します。

20 要素以上では、整列済み・逆順・ほぼ整列済みの入力を先に調べます。分割が必要な場合は 3 点の中央値、128 要素を超える場合は 3 組の中央値の中央値を基準値にします。算術型では分割時の比較結果を添字の増分に変換します。分割の深さが `2 × floor(log2 N)` に達した区間にはヒープソートを使い、最悪計算量を O(N log N) に抑えます。

実行時の再帰はありません。大きい側の区間を保存して小さい側から処理するため、保存のたびに処理中の長さは半分以下になります。固定長版で N ≥ 20 の場合、待ち区間用の配列は `1 + floor(log2(floor(N / 20)))` 枠です。各枠には両端の添字と残りの分割回数を記録し、N に応じて添字の型を選びます。この配列以外にも一時変数や関数呼び出しにスタックを使います。

[PC 上の LLVM libc++ との比較と再現手順](../test_vs/sort_benchmark/README.md)

### 6.3 区間を指定する既存 API

`std::array` と `std::vector` のどちらでも、左右の端を含む区間 `[left, right]` を指定します。

| 関数 | 動作 | 範囲が無効な場合 |
|---|---|---|
| `quick_sort(input, left, right)` | 指定した区間だけを整列 | 変更なし |
| `partition_for_sort(input, left, right)` | 元の右端の値を基準に、未満の要素と以上の要素に分け、基準値の移動先を返す | 変更せず `-1` を返す |

## 7. コピー手段の切り替え

`base_utility_macros.hpp` では、コピー処理の実装を切り替えるマクロが定義されています。

```cpp
// define すると std::copy を使う
#define BASE_UTILITY_USE_STD_COPY_

// define すると memcpy を使う
#define BASE_UTILITY_USE_MEMCPY
```

実際の実装は次の優先順で選ばれます。

1. `BASE_UTILITY_USE_STD_COPY_` が定義されていれば `std::copy` を使う
2. それ以外で `BASE_UTILITY_USE_MEMCPY` が定義されていれば `std::memcpy` を使う
3. どちらも定義されていなければ、独自の再帰テンプレートによるコピーを使う

この設計により、環境や要件に応じて高速化や互換性を調整しやすくなっています。

## 8. 利用上の注意

- 配列・ベクトルのコピー関数は、範囲が有効であることを前提としています。
- `copy` の `destination` は十分なサイズを持つ必要があります。
- 一部のコピー関数は `std::copy` などの前提に依存するため、型に対して比較可能か、メモリとして安全かを確認してください。
- `sort` は安定ソートではありません。

## 9. まとめ

`base_utility.hpp` は、以下のような「基本操作」をまとめた軽量なユーティリティ集です。

- 数値の安全な処理
- コンテナ間のデータコピー
- 部分データの再配置
- 配列・ベクトルの簡単な整列

小さなライブラリでありながら、再利用性や移植性を重視した実装になっており、C++ の基本的なデータ処理を簡潔に行うための基盤として使いやすい設計です。

必要に応じて、このヘッダーを用いた具体例を増やし、より応用的な利用パターンも追加できます。
