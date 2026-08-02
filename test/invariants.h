/* ************************************************************************** */
/*                                                                            */
/*   invariants.h                                                             */
/*                                                                            */
/*   ホワイトボックステスト用の不変条件チェッカ。                             */
/*                                                                            */
/*   「クラッシュしなかった」は正しさの証明にならない。壊れた状態のまま       */
/*   動き続けているだけかもしれない。各操作のあとで内部構造が満たすべき       */
/*   条件を機械的に検査する。                                                 */
/*                                                                            */
/* ************************************************************************** */

#ifndef INVARIANTS_H
# define INVARIANTS_H

# include "malloc_internal.h"
# include <stdio.h>

/*
** 検査する不変条件:
**
**  1. 被覆      ゾーンの全域がブロックで隙間なく覆われている
**  2. 連結      b->next->prev == b (双方向リンクの整合)
**  3. 整列      全ペイロードが 16 バイト境界
**  4. サイズ    使用中は size <= 容量、空きは size == 容量
**  5. 結合      隣り合う空きブロックが存在しない (デフラグ済み)
**  6. 印        全ブロックにマジックナンバーが残っている
**  7. 会計      free_bytes が実測合計と一致
**  8. 純度      TINY ゾーンに SMALL サイズの確保が居ない
*/
static inline int	check_invariants(const char *where)
{
	t_zone	*zone;
	t_block	*block;
	size_t	covered;
	size_t	freeb;
	size_t	cap;
	int		bad;

	bad = 0;
	zone = g_malloc.zones;
	while (zone)
	{
		covered = 0;
		freeb = 0;
		block = zone->blocks;
		while (block)
		{
			cap = block_capacity(zone, block);
			covered += BLOCK_HEADER_SIZE + cap;
			if ((size_t)block_payload(block) % ALIGNMENT)
				bad += !!printf("  [%s] 整列違反 %p\n", where, block_payload(block));
			if (block->next && block->next->prev != block)
				bad += !!printf("  [%s] 連結違反\n", where);
			if (block->magic != BLOCK_MAGIC)
				bad += !!printf("  [%s] マジック破壊\n", where);
			if (block->is_free)
			{
				freeb += block->size;
				if (block->size != cap)
					bad += !!printf("  [%s] 空きブロックの size(%zu) != 容量(%zu)\n",
							where, block->size, cap);
				if (block->next && block->next->is_free)
					bad += !!printf("  [%s] 隣接する空きが未結合\n", where);
			}
			else
			{
				if (block->size > cap)
					bad += !!printf("  [%s] size(%zu) > 容量(%zu)\n",
							where, block->size, cap);
				if (zone->type != ZONE_LARGE
					&& size_to_zone_type(adjust_size(block->size)) != zone->type)
					bad += !!printf("  [%s] ゾーン種別の汚染: type=%d に size=%zu\n",
							where, zone->type, block->size);
			}
			block = block->next;
		}
		if (covered != zone->total_size - ZONE_HEADER_SIZE)
			bad += !!printf("  [%s] 被覆違反 %zu != %zu\n", where,
					covered, zone->total_size - ZONE_HEADER_SIZE);
		if (freeb != zone->free_bytes)
			bad += !!printf("  [%s] 会計違反 %zu != %zu\n", where,
					freeb, zone->free_bytes);
		zone = zone->next;
	}
	return (bad);
}

static inline int	count_zones(void)
{
	t_zone	*zone;
	int		n;

	n = 0;
	zone = g_malloc.zones;
	while (zone)
	{
		n++;
		zone = zone->next;
	}
	return (n);
}

#endif
