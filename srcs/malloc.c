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
**  要求サイズの正規化
** ==========================================================================
**
** 1. size == 0 の扱い
**
**    C 規格は「NULL または一意なポインタ」のどちらでもよいとしている。
**    だが実プログラムを差し替えて動かす以上、システム malloc に合わせて
**    「free できる一意な非 NULL ポインタ」を返す方が安全。
**    NULL を返すと `if (!p) abort();` 型のコードを誤爆させる。
**    最小の 1 バイトを要求したことにして 16 バイト確保する。
**
** 2. アライメント切り上げ
**
**    ペイロード開始位置が 16 の倍数であり続けるには、各ブロックが占める
**    バイト数も 16 の倍数でなければならない。malloc(42) は 48 バイト確保。
**    (利用者に見せるサイズは 42 のまま。block->size に生値を入れる)
**
** 3. 桁あふれ
**
**    align_up は (n + 15) & ~15 なので、n が SIZE_MAX 付近だと一周して
**    小さな値になる。malloc(SIZE_MAX) が「16 バイトの確保に成功」して
**    しまうのが最悪のケース。事前に弾いて NULL を返す。
**
** 戻り値 0 はエラーを意味する (正規化後のサイズが 0 になることはない)。
*/
static size_t	adjust_size(size_t size)
{
	if (size == 0)
		size = 1;
	if (size > (size_t)-1 - (ALIGNMENT - 1))
		return (0);
	return (align_up(size, ALIGNMENT));
}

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

void	*malloc(size_t size)
{
	size_t	need;
	t_block	*block;
	int		type;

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
		return (NULL);
	}
	return (block_payload(block));
}
