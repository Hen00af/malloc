/* ************************************************************************** */
/*                                                                            */
/*   malloc.c                                                                 */
/*                                                                            */
/*   公開 API 本体。ゾーン探索 → なければ生成 → 切り出し。                     */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"
#include <errno.h>

/*
** ==========================================================================
**  TINY / SMALL: 既存ゾーンを探し、なければ新設
** ==========================================================================
**
** free_bytes による事前フィルタは「必要条件であって十分条件ではない」。
** 空き合計が足りていても断片化していて連続領域が取れないことがあるため、
** block_alloc_in_zone が NULL を返したら次のゾーンへ進む。
** ここで打ち切ると、断片化したゾーンが 1 つあるだけで
** 以降すべての確保が失敗するという致命的なバグになる。
**
** どのゾーンにも入らなければ新しいゾーンを mmap する。
** これが「1 回の syscall を 100 個以上の確保で償却する」設計の実体。
*/
static t_block	*alloc_in_zones(int type, size_t need, size_t requested)
{
	t_zone	*zone;
	t_block	*block;

	zone = g_malloc.zones;
	while (zone)
	{
		if (zone->type == type && zone->free_bytes >= need)
		{
			block = block_alloc_in_zone(zone, need, requested);
			if (block)
				return (block);
		}
		zone = zone->next;
	}
	zone = zone_create(type, 0);
	if (!zone)
		return (NULL);
	return (block_alloc_in_zone(zone, need, requested));
}

/*
** ==========================================================================
**  LARGE: 要求ごとに専用ゾーン
** ==========================================================================
**
** subject 指定通り、閾値超えは既存ゾーンに同居させず単独で mmap する。
** ゾーンサイズはページ切り上げなので末尾に端数が残るが、
** その端数は空きブロックとして残るだけで他の確保には使われない
** (探索ループが type で絞っているため)。
** free 時にゾーンごと munmap するので取りこぼしにはならない。
*/
static t_block	*alloc_large(size_t need, size_t requested)
{
	t_zone	*zone;

	zone = zone_create(ZONE_LARGE, need);
	if (!zone)
		return (NULL);
	return (block_alloc_in_zone(zone, need, requested));
}

/*
** ロックを取らない本体。
**
** realloc が内部からこれを呼ぶ。realloc が公開版の malloc を呼ぶ設計だと、
** realloc が握っているロックを malloc がもう一度取ろうとして
** 自己デッドロックする。
**
** 再帰 mutex にすれば動くが、PTHREAD_MUTEX_RECURSIVE は
** 静的初期化子の名前が macOS と Linux で異なり移植性を落とす。
** かつ「どこでロックが取られたか」が曖昧になり保守しづらい。
** ロックを取る層 (公開 API) と取らない層 (内部) を分けるのが素直。
*/
void	*malloc_unlocked(size_t size)
{
	size_t	need;
	t_block	*block;
	int		type;

	debug_load();
	need = adjust_size(size);
	if (need == 0)
	{
		errno = ENOMEM;
		return (NULL);
	}
	type = size_to_zone_type(need);
	if (type == ZONE_LARGE)
		block = alloc_large(need, size);
	else
		block = alloc_in_zones(type, need, size);
	if (!block)
	{
		errno = ENOMEM;
		debug_log("malloc FAILED", NULL, size);
		return (NULL);
	}
	debug_scribble_fresh(block_payload(block), size);
	debug_log("malloc", block_payload(block), size);
	return (block_payload(block));
}

void	*malloc(size_t size)
{
	void	*ptr;

	malloc_lock();
	ptr = malloc_unlocked(size);
	malloc_unlock();
	return (ptr);
}
