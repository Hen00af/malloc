/* ************************************************************************** */
/*                                                                            */
/*   zone.c                                                                   */
/*                                                                            */
/*   OS との唯一の接点。ここだけが mmap / munmap を呼ぶ。                      */
/*   上位の malloc / free / realloc はカーネルを一切意識しない。               */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"
#include <sys/mman.h>
#include <sys/resource.h>

/*
** Linux は MAP_ANONYMOUS が正式名、BSD 系 (macOS) は MAP_ANON。
** 相互に別名として使えることが多いが、環境によっては片方しか定義されない。
*/
#ifndef MAP_ANON
#  define MAP_ANON MAP_ANONYMOUS
#endif

/*
** ==========================================================================
**  mmap ラッパ
** ==========================================================================
**
** 匿名メモリ確保の定型。malloc で使う引数は毎回同じなのでここに閉じ込める。
**
**   addr   = NULL              置き場所は OS に任せる
**   prot   = READ|WRITE        実行は不要 (W^X の観点でも付けない)
**   flags  = PRIVATE|ANON      非共有・ファイル非対応
**   fd     = -1, offset = 0    匿名なので不要
**
** 最大の落とし穴: 失敗値は NULL ではなく MAP_FAILED ((void *)-1)。
** NULL チェックだけで済ませると 0xFFFF...FFFF へ書き込んで SEGV する。
** subject の「いかなる場合も segfault / UB を起こすな」に直撃する典型例。
*/
static void	*zone_mmap(size_t size)
{
	void	*addr;

	addr = mmap(NULL, size, PROT_READ | PROT_WRITE,
			MAP_PRIVATE | MAP_ANON, -1, 0);
	if (addr == MAP_FAILED)
		return (NULL);
	return (addr);
}

/*
** 異常に大きな要求を mmap する前に弾く。
**
** getrlimit(RLIMIT_AS) はプロセスの仮想アドレス空間の上限。
** これを超える要求は必ず失敗するので、カーネルに投げる前に落とす。
** macOS のデフォルトは RLIM_INFINITY なので実質ノーガードだが、
** ulimit -v を設定した環境や Linux では効く。
**
** 上限値は t_state にキャッシュする (getrlimit は syscall)。
** 別のグローバル変数にしないこと。subject の 2 個制限に抵触する。
*/
static int	is_size_sane(size_t size)
{
	struct rlimit	rl;

	if (g_malloc.max_alloc == 0)
	{
		if (getrlimit(RLIMIT_AS, &rl) != 0 || rl.rlim_cur == RLIM_INFINITY)
			g_malloc.max_alloc = (size_t)-1;
		else
			g_malloc.max_alloc = (size_t)rl.rlim_cur;
	}
	return (size <= g_malloc.max_alloc);
}

/*
** ==========================================================================
**  ゾーンリストの連結
** ==========================================================================
**
** アドレス昇順で挿入する。理由は 2 つ:
**
**   1. show_alloc_mem が subject 指定の「アドレス昇順」表示をそのまま
**      リストを舐めるだけで実現できる (表示時にソートしなくてよい)
**   2. free() のポインタ検証で、対象アドレスを超えたら即座に打ち切れる
**
** ゾーン生成は頻度が低い (100 回の malloc につき 1 回程度) ので、
** 挿入が O(n) でも全体の性能には響かない。
*/
static void	zone_insert(t_zone *zone)
{
	t_zone	*cur;

	cur = g_malloc.zones;
	if (!cur || zone < cur)
	{
		zone->next = cur;
		zone->prev = NULL;
		if (cur)
			cur->prev = zone;
		g_malloc.zones = zone;
		return ;
	}
	while (cur->next && cur->next < zone)
		cur = cur->next;
	zone->next = cur->next;
	zone->prev = cur;
	if (cur->next)
		cur->next->prev = zone;
	cur->next = zone;
}

static void	zone_unlink(t_zone *zone)
{
	if (zone->prev)
		zone->prev->next = zone->next;
	else
		g_malloc.zones = zone->next;
	if (zone->next)
		zone->next->prev = zone->prev;
}

/*
** ==========================================================================
**  ゾーンの生成と破棄
** ==========================================================================
**
** 生成直後のゾーンは「全域を覆う 1 個の空きブロック」を持つ。
** これがヘッダに書いた不変条件
** 「ゾーンは常にブロックで完全に覆われている」の初期状態。
**
**   +---------+--------------------------------------------+
**   | t_zone  | t_block (is_free=1, size=残り全部)         |
**   +---------+--------------------------------------------+
**
** 以降 malloc はこのブロックを分割していくだけになる。
**
** payload は LARGE のときだけ意味を持つ (TINY/SMALL のサイズは固定)。
*/
t_zone	*zone_create(int type, size_t payload)
{
	size_t	total;
	t_zone	*zone;
	t_block	*block;

	total = zone_size_for(type, payload);
	if (total == 0 || !is_size_sane(total))
		return (NULL);
	zone = (t_zone *)zone_mmap(total);
	if (!zone)
		return (NULL);
	zone->total_size = total;
	zone->type = type;
	zone->magic = ZONE_MAGIC;
	block = (t_block *)((char *)zone + ZONE_HEADER_SIZE);
	block->size = total - ZONE_HEADER_SIZE - BLOCK_HEADER_SIZE;
	block->next = NULL;
	block->prev = NULL;
	block->is_free = 1;
	block->magic = BLOCK_MAGIC;
	zone->blocks = block;
	zone->free_bytes = block->size;
	zone_insert(zone);
	return (zone);
}

/*
** ゾーン全体を OS に返す。
**
** munmap は mmap と違って「どこから何バイト」を自分で渡す必要がある。
** total_size をゾーンヘッダに保存しているのはこのため。
** ヘッダを潰してから munmap すると渡すサイズが読めなくなるので、
** 先にサイズを控えてから連結を外す。
*/
void	zone_destroy(t_zone *zone)
{
	size_t	total;

	total = zone->total_size;
	zone_unlink(zone);
	zone->magic = 0;
	munmap((void *)zone, total);
}

/*
** ptr がこのゾーンの管理領域内を指しているか。
** free() に渡された不正なポインタを弾くための一次判定に使う。
*/
int	zone_contains(t_zone *zone, void *ptr)
{
	char	*base;

	base = (char *)zone;
	return ((char *)ptr > base && (char *)ptr < base + zone->total_size);
}

/*
** ptr を含むゾーンを探す。見つからなければ NULL。
**
** リストがアドレス昇順なので、ゾーン先頭が ptr を追い越した時点で
** 以降に含むゾーンは存在しない → 打ち切れる。
** 「自分の管理外のポインタを free された」ケースで全ゾーン走査を
** しなくて済む。
**
** これが free() における唯一の「本当に自分のものか」の判定基盤。
** ここを通った時点で、以降のヘッダ読み取りはマップ済み領域内で
** 完結することが保証される = 読み取りで SEGV しない。
*/
t_zone	*zone_find(void *ptr)
{
	t_zone	*zone;

	zone = g_malloc.zones;
	while (zone && (char *)zone <= (char *)ptr)
	{
		if (zone_contains(zone, ptr))
			return (zone);
		zone = zone->next;
	}
	return (NULL);
}

/*
** ゾーンが完全に空か。
** 不変条件「ゾーンは常にブロックで完全に覆われている」と
** free 時の結合により、空のゾーンは必ず「空きブロック 1 個」になる。
** つまりこの判定だけで十分。
*/
int	zone_is_empty(t_zone *zone)
{
	return (zone->blocks->next == NULL && zone->blocks->is_free);
}

/*
** 同じ種別の空ゾーンが自分以外に存在するか。
**
** 空になった TINY / SMALL ゾーンを即座に munmap すると、
** 「確保 → 解放 → 確保」を繰り返すプログラムで mmap/munmap が往復し、
** subject の「munmap の回数も減らせ」に反する。
** 各サイズクラスにつき空ゾーンを 1 つだけキャッシュとして残す。
*/
int	zone_has_other_empty(t_zone *self)
{
	t_zone	*zone;

	zone = g_malloc.zones;
	while (zone)
	{
		if (zone != self && zone->type == self->type && zone_is_empty(zone))
			return (1);
		zone = zone->next;
	}
	return (0);
}
