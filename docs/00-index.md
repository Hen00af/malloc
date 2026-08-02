# malloc 実装のための周辺知識 ── 講義シリーズ

42 の `malloc`（A rather UNIX project, v6.3）を実装するために必要な背景知識を、
全 4 章で体系的に扱う。

subject に書かれた要求（TINY/SMALL/LARGE の閾値、`show_alloc_mem` の設計、
Makefile の `$HOSTTYPE` 処理、bonus のスレッド安全性）を、
**暗記ではなく「なぜそう書いてあるか」から再導出できる状態**を目標とする。

---

## 章立て

| 章 | テーマ | 内容 | 分量 |
|---|---|---|---|
| **[A](A-virtual-memory-and-mmap.md)** | 仮想メモリと mmap | アドレス空間 / ページ / デマンドページング / brk vs mmap / mmap の落とし穴 / getrlimit | 中 |
| **[B](B-block-management.md)** | ブロック管理と断片化 | アラインメント / ブロックヘッダ設計 / free list の 3 方式 / first fit・best fit / splitting・coalescing / 内部・外部断片化 / ビット詰め技法 / 不正ポインタ検出 / 閾値決定 | **最大（全体の4割）** |
| **C** | 共有ライブラリとシンボル乗っ取り | `.so` / `.dylib` の作り方 / `-fPIC` / `$HOSTTYPE` と Makefile / `DYLD_INSERT_LIBRARIES`・`LD_PRELOAD` による interposition / 自己再帰の罠（printf が malloc を呼ぶ）/ なぜ libft が必要か | 中 |
| **D** | 堅牢性と応用（bonus 領域） | スレッド安全性（mutex・ロック粒度・arena/tcache）/ 境界ケース（`malloc(0)`・`free(NULL)`・`realloc(ptr,0)`・double free 検出）/ デバッグ機構（`MallocScribble` 系・guard page・ASAN の原理） | 中 |

**A + B で mandatory のコアは書ける。** C は提出形式、D は bonus に対応する。
実装に入るなら第B章の直後が自然な区切り。

---

## 解答編

| ファイル | 内容 |
|---|---|
| [A-answers.md](A-answers.md) | 第A章 理解確認の解答 + 採点 |

---

## 前提環境（実測値）

本シリーズの数値はこの環境で実測したものに基づく。

```
Platform            : Darwin 24.6.0 (macOS, Apple Silicon)
uname -m            : arm64
uname -s            : Darwin
HOSTTYPE            : arm64_Darwin

getpagesize()       : 16384      ← Linux x86-64 の 4096 とは異なるので注意
sysconf(_SC_PAGESIZE): 16384

sizeof(void*)       : 8
_Alignof(max_align_t): 8
_Alignof(__int128)  : 16         ← 規格上の 8 を超える要求を持つ型が実在する

RLIMIT_AS  cur      : RLIM_INFINITY
RLIMIT_DATA cur     : RLIM_INFINITY

システム malloc の戻り値: 下位 4bit が常に 0（= 16 バイト境界）
```

---

## 本シリーズで採用する設計値（第B章 B-10 で導出）

```c
#define ALIGNMENT            16     /* 16 バイト境界 */
#define TINY_MAX            128     /* subject の n */
#define SMALL_MAX          1024     /* subject の m */
#define BLOCK_HEADER_SIZE    32     /* 素朴版。16 まで削減可能（B-2） */
#define ZONE_HEADER_SIZE     48
/* N, M（ゾーンサイズ）は実行時に getpagesize() から計算する */
```

このページサイズ 16384 の環境では:

```
TINY ゾーン  = 16384  (1 ページ)  → 102 個収容  ページ利用率 98%
SMALL ゾーン = 114688 (7 ページ)  → 108 個収容  ページ利用率 92%
LARGE        = 要求ごとに個別 mmap
```
