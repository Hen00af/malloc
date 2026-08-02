/* ************************************************************************** */
/*                                                                            */
/*   block.c                                                                  */
/*                                                                            */
/*   ゾーン内部の切り分け。ここが断片化の挙動を決める。                       */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"

/*
** ==========================================================================
**  ヘッダとペイロードの往復
** ==========================================================================
**
**     +----------------+---------------------------+
**     | t_block (32B)  | payload                   |
**     +----------------+---------------------------+
**     ^                ^
**     block            malloc の戻り値
**
** この 32 バイトの差がすべて。free(ptr) はまず ptr を 32 バイト戻して
** ヘッダを読むところから始まる。
*/
void	*block_payload(t_block *block)
{
	return ((void *)((char *)block + BLOCK_HEADER_SIZE));
}

t_block	*payload_block(void *ptr)
{
	return ((t_block *)((char *)ptr - BLOCK_HEADER_SIZE));
}

/*
** ==========================================================================
**  空きブロック探索 ── first fit
** ==========================================================================
**
** 方式の比較:
**
**   first fit : 先頭から見て最初に入るものを使う。速い。
**               先頭付近に小さな空きが溜まりやすい。
**   best  fit : 全部見て最も無駄の少ないものを使う。断片化は減るが
**               毎回リスト全走査になり、極小の使えない断片を量産する。
**   next  fit : 前回の続きから探す。分散するが局所性が落ちる。
**
** first fit を採る。malloc は 1 プロセスで数百万回呼ばれるため、
** 全走査を避けられることの価値が大きい。best fit が減らす断片化は
** 後述の split 閾値と free 時の coalescing でおおむね回収できる。
*/
t_block	*block_find_free(t_zone *zone, size_t size)
{
	t_block	*block;

	block = zone->blocks;
	while (block)
	{
		if (block->is_free && block->size >= size)
			return (block);
		block = block->next;
	}
	return (NULL);
}

/*
** ==========================================================================
**  分割 ── split
** ==========================================================================
**
** 大きな空きブロックから要求分だけ切り出し、残りを新しい空きブロックにする。
**
**   分割前:  [hdr][         free 1000 bytes          ]
**   分割後:  [hdr][ used 100 ][hdr][ free 868 bytes  ]
**                             ^^^^^ 新しいヘッダに 32 バイト持っていかれる
**
** 分割しない条件が重要。残りが「ヘッダ + 最小ペイロード」に満たないなら
** 分割してはいけない。
**
**   - 残り 32 バイト以下 → ヘッダすら置けない。領域を破壊する
**   - 残り 40 バイト     → ヘッダ 32 + ペイロード 8。16 バイト境界を割る
**                          うえ、8 バイトの空きブロックは誰にも使えない
**                          (外部断片化のゴミが増えるだけ)
**
** よって閾値は BLOCK_HEADER_SIZE + ALIGNMENT = 48 バイト。
** これを下回る端数は切り出さず、要求されたブロックに含めたままにする
** (内部断片化として飲む)。「使えないゴミを量産するより、
** 少し多めに渡して後で丸ごと再利用できる方がよい」という判断。
**
** 戻り値: 新しくできた空きブロック。分割しなかったときは NULL。
*/
t_block	*block_split(t_block *block, size_t size)
{
	t_block	*rest;

	if (block->size < size + BLOCK_HEADER_SIZE + ALIGNMENT)
		return (NULL);
	rest = (t_block *)((char *)block + BLOCK_HEADER_SIZE + size);
	rest->size = block->size - size - BLOCK_HEADER_SIZE;
	rest->is_free = 1;
	rest->magic = BLOCK_MAGIC;
	rest->prev = block;
	rest->next = block->next;
	if (block->next)
		block->next->prev = rest;
	block->next = rest;
	block->size = size;
	return (rest);
}

/*
** ==========================================================================
**  ゾーンからの切り出し
** ==========================================================================
**
** free_bytes の会計をこの 1 箇所に集約する。
** 分割の有無で加減算が変わるため、split 側と分散させるとほぼ確実にずれる。
**
**   1. 見つけたブロックは空きプールから抜ける → free_bytes -= block->size
**   2. 分割できたら残りが空きプールに入る     → free_bytes += rest->size
**
** 差額 (size + BLOCK_HEADER_SIZE) がこの確保で消費された空き容量。
*/
t_block	*block_alloc_in_zone(t_zone *zone, size_t size)
{
	t_block	*block;
	t_block	*rest;

	block = block_find_free(zone, size);
	if (!block)
		return (NULL);
	zone->free_bytes -= block->size;
	rest = block_split(block, size);
	if (rest)
		zone->free_bytes += rest->size;
	block->is_free = 0;
	return (block);
}
