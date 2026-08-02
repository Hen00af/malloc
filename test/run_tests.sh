#!/bin/sh
# ****************************************************************************
#
#   run_tests.sh
#
#   全テストを実行する。プロジェクトルートで `make test` から呼ばれる。
#
# ****************************************************************************

set -u
cd "$(dirname "$0")" || exit 1

FAIL=0
UNAME_S=$(uname -s)

run() {
	printf '\n'
	"$@" || FAIL=$((FAIL + 1))
}

# --------------------------------------------------------------------------
#  ホワイトボックス
# --------------------------------------------------------------------------
run ./test_core
run ./test_thread

# --------------------------------------------------------------------------
#  ブラックボックス: 実際に差し替えて動くか
#
#  macOS 15 では DYLD_FORCE_FLAT_NAMESPACE で malloc を乗っ取れないため、
#  __DATA,__interpose を持つ preload 変種を使う。
#  Linux は ELF のフラット名前空間なので通常の成果物で LD_PRELOAD が効く。
# --------------------------------------------------------------------------
printf '\n========== 差し替えテスト ==========\n'

printf '\n[基準] システム malloc\n'
./test_replace || FAIL=$((FAIL + 1))

if [ "$UNAME_S" = "Darwin" ]; then
	LIB="$(cd .. && pwd)/libft_malloc_preload.so"
	PRELOAD_VAR="DYLD_INSERT_LIBRARIES"
else
	LIB="$(cd .. && pwd)/libft_malloc.so"
	PRELOAD_VAR="LD_PRELOAD"
fi

if [ ! -e "$LIB" ]; then
	printf '\n差し替え用ライブラリが無い: %s\n' "$LIB"
	printf 'プロジェクトルートで make preload を実行してください\n'
	FAIL=$((FAIL + 1))
else
	printf '\n[差替] %s=%s\n' "$PRELOAD_VAR" "$(basename "$LIB")"
	env "$PRELOAD_VAR=$LIB" ./test_replace || FAIL=$((FAIL + 1))

	printf '\n[差替] 自前 malloc が実際に呼ばれている証拠\n'
	N=$(env "$PRELOAD_VAR=$LIB" MallocVerbose=1 ./test_replace 2>&1 \
		| grep -c '^\[ft_malloc\]')
	printf '  自前 malloc が処理した操作数: %s\n' "$N"
	if [ "$N" -lt 100 ]; then
		printf '  FAIL: 差し替えが効いていない\n'
		FAIL=$((FAIL + 1))
	else
		printf '  OK\n'
	fi

	printf '\n[差替] デバッグ機能を有効にしても動くか\n'
	env "$PRELOAD_VAR=$LIB" MallocScribble=1 MallocPreScribble=1 \
		./test_replace >/dev/null 2>&1 \
		&& printf '  MallocScribble + MallocPreScribble  OK\n' \
		|| { printf '  FAIL\n'; FAIL=$((FAIL + 1)); }
fi

printf '\n====================================\n'
if [ "$FAIL" -eq 0 ]; then
	printf 'すべてのテストに成功\n'
	exit 0
fi
printf '失敗した項目: %d\n' "$FAIL"
exit 1
