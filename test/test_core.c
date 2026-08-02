/* ************************************************************************** */
/*                                                                            */
/*   test_core.c                                                              */
/*                                                                            */
/*   malloc / free / realloc / calloc のホワイトボックステスト。               */
/*   各ステップのあとで内部構造の不変条件を検査する。                         */
/*                                                                            */
/* ************************************************************************** */

#include "invariants.h"
#include <string.h>
#include <errno.h>

static int	g_fail = 0;

static void	ok(const char *name, int cond)
{
	printf("  %-52s %s\n", name, cond ? "OK" : "FAIL");
	if (!cond)
		g_fail++;
}

static void	test_sizes(void)
{
	size_t	cases[] = {0, 1, 15, 16, 42, 128, 129, 1024, 1025, 3725, 48847};
	void	*ptr;
	size_t	i;
	int		aligned;
	int		exact;

	printf("\n[1] 要求サイズの保存とアライメント\n");
	aligned = 1;
	exact = 1;
	i = 0;
	while (i < sizeof(cases) / sizeof(*cases))
	{
		ptr = malloc(cases[i]);
		if (!ptr)
			exact = 0;
		else
		{
			if ((size_t)ptr % ALIGNMENT)
				aligned = 0;
			if (payload_block(ptr)->size != cases[i])
				exact = 0;
			memset(ptr, 0xCD, cases[i]);
			free(ptr);
		}
		i++;
	}
	ok("全確保が16バイト境界", aligned);
	ok("要求サイズがそのまま保持される", exact);
	ok("不変条件", check_invariants("sizes") == 0);
}

static void	test_classes(void)
{
	void	*t;
	void	*s;
	void	*l;

	printf("\n[2] サイズクラスの振り分け\n");
	t = malloc(TINY_MAX);
	s = malloc(TINY_MAX + 1);
	l = malloc(SMALL_MAX + 1);
	ok("128 バイトは TINY", zone_find(t)->type == ZONE_TINY);
	ok("129 バイトは SMALL", zone_find(s)->type == ZONE_SMALL);
	ok("1025 バイトは LARGE", zone_find(l)->type == ZONE_LARGE);
	ok("LARGE は専用ゾーン", zone_find(l) != zone_find(t));
	free(t);
	free(s);
	free(l);
	ok("不変条件", check_invariants("classes") == 0);
}

static void	test_capacity(void)
{
	int		count;
	int		zones_before;
	void	*ptr;

	printf("\n[3] ゾーン容量と syscall の償却\n");
	zones_before = count_zones();
	count = 0;
	while (count < 100)
	{
		ptr = malloc(TINY_MAX);
		if (!ptr)
			break ;
		count++;
	}
	ok("TINY を 100 個確保できる (subject 要求)", count == 100);
	printf("      ゾーン増加: %d\n", count_zones() - zones_before);
	ok("1 ゾーンにほぼ収まる", count_zones() - zones_before <= 2);
	ok("不変条件", check_invariants("capacity") == 0);
}

/*
** 不正なポインタを volatile 経由で渡す。
** 直接書くとコンパイラが -Wfree-nonheap-object で弾く。
** 警告を無効化するのではなく、意図的に「静的には追えない」形にして
** 実行時に本当にその値が free へ渡るようにする。
*/
static void	*opaque(void *ptr)
{
	void *volatile	hidden = ptr;

	return (hidden);
}

static void	test_bad_free(void)
{
	int		stack_var;
	char	*ptr;

	printf("\n[4] 不正な free で落ちないか\n");
	free(NULL);
	free(opaque(&stack_var));
	free(opaque((void *)0x1234));
	free(opaque((void *)&test_bad_free));
	ptr = malloc(100);
	free(ptr + 10);
	free(ptr + 1);
	free(ptr);
	free(ptr);
	ok("NULL/スタック/野良/中央/二重解放 すべて生存", 1);
	ok("不変条件", check_invariants("bad_free") == 0);
}

static void	test_coalesce(void)
{
	void	*keeper;
	void	*a;
	void	*b;
	void	*c;
	void	*big;

	printf("\n[5] 結合 (デフラグ)\n");
	keeper = malloc(16);
	a = malloc(100);
	b = malloc(100);
	c = malloc(100);
	free(a);
	free(b);
	free(c);
	big = malloc(300);
	ok("100x3 解放後に 300 が取れる (結合の実証)", big != NULL);
	free(big);
	free(keeper);
	ok("不変条件", check_invariants("coalesce") == 0);
}

static void	test_realloc(void)
{
	char	*ptr;
	int		kept;
	int		i;
	void	*grown;
	int		moves;
	size_t	n;

	printf("\n[6] realloc\n");
	ok("realloc(NULL, n) == malloc(n)", realloc(NULL, 64) != NULL);
	ptr = malloc(50);
	i = 0;
	while (i < 50)
	{
		ptr[i] = (char)('a' + i % 26);
		i++;
	}
	ptr = realloc(ptr, 5000);
	kept = 1;
	i = 0;
	while (i < 50)
	{
		if (ptr[i] != (char)('a' + i % 26))
			kept = 0;
		i++;
	}
	ok("拡大でデータが保たれる", kept);
	ptr = realloc(ptr, 20);
	kept = 1;
	i = 0;
	while (i < 20)
	{
		if (ptr[i] != (char)('a' + i % 26))
			kept = 0;
		i++;
	}
	ok("縮小でデータが保たれる", kept);
	ok("realloc(ptr, 0) は非NULL (macOS 実機と同じ)", realloc(ptr, 0) != NULL);
	ok("realloc(野良ptr) は NULL", realloc((void *)0x1234, 10) == NULL);
	grown = malloc(64);
	moves = 0;
	n = 64;
	while (n <= TINY_MAX)
	{
		if (realloc(grown, n) != grown)
			moves++;
		n += 16;
	}
	ok("同一クラス内の拡張は移動しない (in-place)", moves == 0);
	free(grown);
	ok("不変条件", check_invariants("realloc") == 0);
}

static void	test_calloc(void)
{
	size_t			cases[] = {1, 100, 5000, 100000};
	unsigned char	*ptr;
	size_t			i;
	size_t			j;
	int				zeroed;

	printf("\n[7] calloc\n");
	zeroed = 1;
	i = 0;
	while (i < sizeof(cases) / sizeof(*cases))
	{
		ptr = calloc(cases[i], 1);
		j = 0;
		while (j < cases[i])
		{
			if (ptr[j])
				zeroed = 0;
			j++;
		}
		free(ptr);
		i++;
	}
	ok("TINY/SMALL/LARGE すべてゼロ埋め", zeroed);
	ok("掛け算あふれを検出", calloc((size_t)-1 / 2, 4) == NULL);
	ok("不変条件", check_invariants("calloc") == 0);
}

static void	test_errors(void)
{
	printf("\n[8] エラー処理\n");
	errno = 0;
	ok("malloc(SIZE_MAX) は NULL", malloc((size_t)-1) == NULL);
	ok("errno = ENOMEM", errno == ENOMEM);
	ok("malloc(SIZE_MAX - 8) は NULL", malloc((size_t)-1 - 8) == NULL);
}

static void	test_stress(void)
{
	void		*slot[256];
	unsigned	seed;
	int			i;
	int			k;
	size_t		n;

	printf("\n[9] ランダム確保/解放 10 万回\n");
	memset(slot, 0, sizeof(slot));
	seed = 12345;
	i = 0;
	while (i < 100000)
	{
		seed = seed * 1103515245 + 12345;
		k = (seed >> 16) % 256;
		if (slot[k])
		{
			free(slot[k]);
			slot[k] = NULL;
		}
		else
		{
			n = ((seed >> 8) % 2000) + 1;
			slot[k] = malloc(n);
			if (slot[k])
				memset(slot[k], (int)k, n);
		}
		i++;
	}
	ok("完走", 1);
	ok("不変条件", check_invariants("stress") == 0);
	i = 0;
	while (i < 256)
		free(slot[i++]);
	ok("全解放後の不変条件", check_invariants("stress-end") == 0);
	printf("      残ゾーン数 %d (空ゾーンのキャッシュ)\n", count_zones());
}

int	main(void)
{
	printf("========== ft_malloc core tests ==========\n");
	test_sizes();
	test_classes();
	test_capacity();
	test_bad_free();
	test_coalesce();
	test_realloc();
	test_calloc();
	test_errors();
	test_stress();
	printf("\n==========================================\n");
	if (g_fail == 0)
		printf("すべて成功\n");
	else
		printf("失敗 %d 件\n", g_fail);
	return (g_fail != 0);
}
