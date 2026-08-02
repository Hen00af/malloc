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
**  ブロックの実容量
** ==========================================================================
**
** 使用中ブロックの size は「利用者の要求サイズ」であって容量ではない
** (理由はヘッダのコメント参照)。実際に使える容量はレイアウトから導出する。
**
** ブロックは隙間なく並んでいるという不変条件があるので、
**
**     容量 = 次のブロックの先頭 - 自分の先頭 - ヘッダ 32 バイト
**
** 末尾ブロックには「次」がないので、代わりにゾーン終端との距離を使う。
** ゾーンを引数に取るのはこのためだけ。
*/
size_t	block_capacity(t_zone *zone, t_block *block)
{
	char	*end;

	if (block->next)
		end = (char *)block->next;
	else
		end = (char *)zone + zone->total_size;
	return ((size_t)(end - (char *)block) - BLOCK_HEADER_SIZE);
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
** 引数 need はアライメント調整済みのサイズ (16 の倍数)。
** 要求サイズそのものではないことに注意。切り出す位置は 16 の倍数でなければ
** 次のブロックのペイロードが境界を割る。
**
** 戻り値: 新しくできた空きブロック。分割しなかったときは NULL。
*/
t_block	*block_split(t_block *block, size_t need)
{
	t_block	*rest;

	if (block->size < need + BLOCK_HEADER_SIZE + ALIGNMENT)
		return (NULL);
	rest = (t_block *)((char *)block + BLOCK_HEADER_SIZE + need);
	rest->size = block->size - need - BLOCK_HEADER_SIZE;
	rest->is_free = 1;
	rest->magic = BLOCK_MAGIC;
	rest->prev = block;
	rest->next = block->next;
	if (block->next)
		block->next->prev = rest;
	block->next = rest;
	block->size = need;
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
** 差額 (need + BLOCK_HEADER_SIZE) がこの確保で消費された空き容量。
**
** need      : アライメント調整後のサイズ。探索と分割に使う。
** requested : 利用者が渡した生のサイズ。確定後に size へ書き込む。
**             以降このブロックの size は「要求サイズ」を意味し、
**             容量が要るときは block_capacity() で導出する。
*/
t_block	*block_alloc_in_zone(t_zone *zone, size_t need, size_t requested)
{
	t_block	*block;
	t_block	*rest;

	block = block_find_free(zone, need);
	if (!block)
		return (NULL);
	zone->free_bytes -= block->size;
	rest = block_split(block, need);
	if (rest)
		zone->free_bytes += rest->size;
	block->is_free = 0;
	block->size = requested;
	return (block);
}
