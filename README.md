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
make clean    # .o を削除
make fclean   # 生成物をすべて削除
make re
```

`$HOSTTYPE` が未定義の場合は `uname -m`_`uname -s` が自動で使われる。

## 使い方

```sh
# macOS
DYLD_INSERT_LIBRARIES=./libft_malloc.so DYLD_FORCE_FLAT_NAMESPACE=1 ./your_program

# Linux
LD_PRELOAD=./libft_malloc.so ./your_program
```

## ドキュメント

実装の背景知識は [docs/00-index.md](docs/00-index.md) の講義シリーズにまとめてある。
