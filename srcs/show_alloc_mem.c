/* ************************************************************************** */
/*                                                                            */
/*   show_alloc_mem.c                                                         */
/*                                                                            */
/*   subject 指定の可視化関数。                                               */
/*                                                                            */
/*   期待される出力形式:                                                      */
/*                                                                            */
/*     TINY : 0xA0000                                                         */
/*     0xA0020 - 0xA004A : 42 bytes                                           */
/*     0xA006A - 0xA00BE : 84 bytes                                           */
/*     SMALL : 0xAD000                                                        */
/*     0xAD020 - 0xADEAD : 3725 bytes                                         */
/*     LARGE : 0xB0000                                                        */
/*     0xB0020 - 0xBBEEF : 48847 bytes                                        */
/*     Total : 52698 bytes                                                    */
/*                                                                            */
/*   例から読み取れる仕様:                                                    */
/*                                                                            */
/*   1. 終端アドレス = 開始アドレス + 表示バイト数                            */
/*        0xA004A - 0xA0020 = 42                                              */
/*      つまり終端は「最後のバイトの次」ではなく開始+サイズ。                 */
/*                                                                            */
/*   2. 表示サイズは要求サイズそのもの (42, 3725, 48847 はどれも 16 の倍数    */
/*      ではない)。切り上げ後の容量ではない。PR#5 でブロックに要求サイズを    */
/*      保持するようにしたのはこのため。                                      */
/*                                                                            */
/*   3. Total は使用中ブロックの合計。42 + 84 + 3725 + 48847 = 52698 で       */
/*      例の値と一致する。空きブロックは数えない。                            */
/*                                                                            */
/*   4. 空きブロックは表示しない (例に free の行がない)。                     */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"
#include <unistd.h>

static const char	*type_label(int type)
{
	if (type == ZONE_TINY)
		return ("TINY");
	if (type == ZONE_SMALL)
		return ("SMALL");
	return ("LARGE");
}

/*
** 1 ブロック分の行。
**
**   0xA0020 - 0xA004A : 42 bytes
**
** 開始はペイロード先頭 (malloc が返したアドレス)。ヘッダは見せない。
*/
static void	print_block(t_outbuf *buf, t_block *block)
{
	char	*start;

	start = (char *)block_payload(block);
	out_ptr(buf, start);
	out_str(buf, " - ");
	out_ptr(buf, start + block->size);
	out_str(buf, " : ");
	out_unbr(buf, block->size);
	out_str(buf, " bytes\n");
}

/*
** 1 ゾーン分。使用中ブロックだけを出し、その合計を返す。
*/
static size_t	print_zone(t_outbuf *buf, t_zone *zone)
{
	t_block	*block;
	size_t	used;

	out_str(buf, type_label(zone->type));
	out_str(buf, " : ");
	out_ptr(buf, (void *)zone);
	out_str(buf, "\n");
	used = 0;
	block = zone->blocks;
	while (block)
	{
		if (!block->is_free)
		{
			print_block(buf, block);
			used += block->size;
		}
		block = block->next;
	}
	return (used);
}

/*
** TINY → SMALL → LARGE の順に、各種別の中はアドレス昇順で出す。
**
** ゾーンリストは PR#3 の時点でアドレス昇順に維持してあるので、
** ここでソートする必要はない。種別ごとに 3 回舐めるだけでよい。
** 「表示のためにソートする」= 表示時に確保が必要になる、を避けている
** (malloc の中で malloc はできない)。
*/
void	show_alloc_mem(void)
{
	t_outbuf	buf;
	t_zone		*zone;
	size_t		total;
	int			type;

	malloc_lock();
	out_init(&buf, STDOUT_FILENO);
	total = 0;
	type = ZONE_TINY;
	while (type <= ZONE_LARGE)
	{
		zone = g_malloc.zones;
		while (zone)
		{
			if (zone->type == type)
				total += print_zone(&buf, zone);
			zone = zone->next;
		}
		type++;
	}
	out_str(&buf, "Total : ");
	out_unbr(&buf, total);
	out_str(&buf, " bytes\n");
	out_flush(&buf);
	malloc_unlock();
}
