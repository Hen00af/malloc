# ft_malloc

42 課題 `malloc` — `mmap(2)` / `munmap(2)` のみを使って libc の
`malloc(3)` / `free(3)` / `realloc(3)` を再実装した共有ライブラリ。

```
libft_malloc_$(HOSTTYPE).so   (実体)
libft_malloc.so -> 上記        (シンボリックリンク)
```

## 設計の要点

| 項目 | 値 | 根拠 |
|---|---|---|
| アライメント | 16 bytes | arm64 / x86_64 の `max_align_t` |
| TINY 上限 (n) | 128 bytes | TINY ゾーンが 16KiB ページ 1 枚に収まる |
| SMALL 上限 (m) | 1024 bytes | 〃 7 ページで 100 個以上収容 |
| ブロックヘッダ | 32 bytes | 16 の倍数、ペイロードのアライメントを保つ |
| ゾーンヘッダ | 48 bytes | 〃 |
| 1 ゾーンの最低収容数 | 100 | subject 要求。syscall の償却率 |

ゾーンサイズはすべて `getpagesize()`（Linux では `sysconf(_SC_PAGESIZE)`）の
倍数に切り上げる。

## ビルド

```sh
make          # libft → libft_malloc_$(HOSTTYPE).so → symlink
make preload  # 差し替え専用の変種 (macOS で必要。下記)
make test     # 全テスト実行
make clean    # .o を削除
make fclean   # 生成物をすべて削除
make re
```

`$HOSTTYPE` が未定義の場合は `uname -m`_`uname -s` が自動で使われる。

## 使い方

### リンクして使う

```sh
cc your_program.c -L. -lft_malloc
```

### 既存プログラムを差し替える

```sh
# Linux
LD_PRELOAD=./libft_malloc.so ./your_program

# macOS
make preload
DYLD_INSERT_LIBRARIES=$PWD/libft_malloc_preload.so ./your_program
```

**macOS で専用の変種が必要な理由。**
macOS 15 では `DYLD_INSERT_LIBRARIES` + `DYLD_FORCE_FLAT_NAMESPACE=1` では
`malloc` を乗っ取れない（実測。ライブラリはロードされ、シンボルも
エクスポートされているのに、呼び出しは libSystem に行く）。

現行 dyld で確実なのは `__DATA,__interpose` セクションによる interposing。
ただしこの仕組みは「置換対象アドレスがリンク時に確定していること」を要求し、
**自分の image が `malloc` を定義していると `&malloc` が自己参照になって
何も起きない**（実験で確認済み）。

そこで `make preload` は実装の名前を `ft_*` にずらした変種を別途ビルドする。
subject の成果物 `libft_malloc_$(HOSTTYPE).so` の中身と挙動は一切変わらない。

## テスト

```sh
make test
```

| テスト | 内容 |
|---|---|
| `test_core` | ホワイトボックス。各操作後に内部構造の不変条件を検査 |
| `test_thread` | 8スレッド並行 + malloc 稼働中の fork |
| `test_replace` | ft_malloc を知らない普通のプログラム。差し替えて実行 |

検査する不変条件: 被覆（隙間なし）/ 双方向リンク / 16バイト境界 /
`size ≤ 容量` / 隣接空きブロックの結合済み / マジックナンバー /
`free_bytes` の会計 / ゾーン種別の純度

## デバッグ機能（bonus）

環境変数で切り替える。システム malloc の同名変数に倣っている。

| 変数 | 効果 |
|---|---|
| `MallocScribble=1` | 解放時に `0x55` で埋める → use-after-free が即 SEGV で露見 |
| `MallocPreScribble=1` | 確保時に `0xAA` で埋める → 未初期化領域の読み出しが露見 |
| `MallocVerbose=1` | 全操作を stderr に記録 |
| `MallocDumpAtExit=1` | 終了時に `show_alloc_mem_ex()` を出力 → 解放漏れ検出 |

```sh
MallocScribble=1 MallocPreScribble=1 ./your_program
```

`show_alloc_mem_ex()` は空きブロック・16進ダンプ・断片化率を含む詳細を出す。

## ドキュメント

実装の背景知識は [docs/00-index.md](docs/00-index.md) の講義シリーズにまとめてある。
