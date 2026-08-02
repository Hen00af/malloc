/* ************************************************************************** */
/*                                                                            */
/*   show_alloc_mem_ex.c                                                      */
/*                                                                            */
/*   bonus: 拡張表示。show_alloc_mem に対して以下を追加する。                  */
/*                                                                            */
/*     - 空きブロックも表示する (断片化の様子が見える)                        */
/*     - 確保領域の 16 進ダンプ                                               */
/*     - ゾーン単位・全体の統計 (使用率・断片化率)                            */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"
#include "libft.h"
#include <unistd.h>

/*
** ダンプは 1 ブロックあたりこの上限までにする。
** 48847 バイトの LARGE 確保をそのまま全部出すと 3000 行になり、
** デバッグ出力として使い物にならない。
*/
# define DUMP_LIMIT	64

typedef struct s_stats
{
	size_t	mapped;
	size_t	used;
	size_t	free_total;
	size_t	free_largest;
	size_t	overhead;
	size_t	blocks;
}	t_stats;

static const char	*type_label(int type)
{
	if (type == ZONE_TINY)
		return ("TINY");
	if (type == ZONE_SMALL)
		return ("SMALL");
	return ("LARGE");
}

/*
** 16 進ダンプ。1 行 16 バイト、右側に ASCII を添える。
**
**   0000  41 41 41 41 42 42 42 42  |AAAABBBB|
*/
static void	dump_line(t_outbuf *buf, unsigned char *p, size_t off, size_t n)
{
	const char	*digits = "0123456789ABCDEF";
	size_t		i;

	out_str(buf, "      ");
	out_unbr(buf, off);
	out_str(buf, "  ");
	i = 0;
	while (i < 16)
	{
		if (i < n)
		{
			out_str(buf, (char [3]){digits[p[i] >> 4], digits[p[i] & 0xF], 0});
			out_str(buf, " ");
		}
		else
			out_str(buf, "   ");
		i++;
	}
	out_str(buf, " |");
	i = 0;
	while (i < n)
	{
		if (p[i] >= 32 && p[i] < 127)
			out_str(buf, (char [2]){(char)p[i], 0});
		else
			out_str(buf, ".");
		i++;
	}
	out_str(buf, "|\n");
}

static void	dump_payload(t_outbuf *buf, t_block *block)
{
	unsigned char	*p;
	size_t			shown;
	size_t			limit;
	size_t			chunk;

	p = (unsigned char *)block_payload(block);
	limit = block->size;
	if (limit > DUMP_LIMIT)
		limit = DUMP_LIMIT;
	shown = 0;
	while (shown < limit)
	{
		chunk = limit - shown;
		if (chunk > 16)
			chunk = 16;
		dump_line(buf, p + shown, shown, chunk);
		shown += chunk;
	}
	if (block->size > DUMP_LIMIT)
	{
		out_str(buf, "      ... (");
		out_unbr(buf, block->size - DUMP_LIMIT);
		out_str(buf, " bytes 省略)\n");
	}
}

static void	print_block_ex(t_outbuf *buf, t_zone *zone, t_block *block)
{
	char	*start;

	start = (char *)block_payload(block);
	if (block->is_free)
		out_str(buf, "  [free] ");
	else
		out_str(buf, "  [used] ");
	out_ptr(buf, start);
	out_str(buf, " - ");
	out_ptr(buf, start + block->size);
	out_str(buf, " : ");
	out_unbr(buf, block->size);
	out_str(buf, " bytes (容量 ");
	out_unbr(buf, block_capacity(zone, block));
	out_str(buf, ")\n");
	if (!block->is_free && block->size > 0)
		dump_payload(buf, block);
}

static void	collect_zone(t_outbuf *buf, t_zone *zone, t_stats *st)
{
	t_block	*block;

	out_str(buf, type_label(zone->type));
	out_str(buf, " : ");
	out_ptr(buf, (void *)zone);
	out_str(buf, " (");
	out_unbr(buf, zone->total_size);
	out_str(buf, " bytes mapped)\n");
	st->mapped += zone->total_size;
	st->overhead += ZONE_HEADER_SIZE;
	block = zone->blocks;
	while (block)
	{
		print_block_ex(buf, zone, block);
		st->overhead += BLOCK_HEADER_SIZE;
		st->blocks++;
		if (block->is_free)
		{
			st->free_total += block->size;
			if (block->size > st->free_largest)
				st->free_largest = block->size;
		}
		else
			st->used += block->size;
		block = block->next;
	}
}

/*
** 断片化率 = 1 - (最大の空きブロック / 空き合計)
**
** 空きが 1 つの塊にまとまっていれば 0%。
** 同じ空き容量が細かく散らばっているほど 100% に近づく。
** 「空きは十分あるのに大きな確保が失敗する」度合いを 1 つの数字にしたもの。
**
** 浮動小数点は使わない。malloc の実装で FPU を触ると、
** シグナルハンドラや初期化前の文脈で呼ばれたときに問題になりうる。
*/
static void	print_summary(t_outbuf *buf, t_stats *st)
{
	out_str(buf, "---------------- summary ----------------\n");
	out_str(buf, "  mapped        : ");
	out_unbr(buf, st->mapped);
	out_str(buf, " bytes (");
	out_unbr(buf, st->mapped / ft_page_size());
	out_str(buf, " pages)\n  in use        : ");
	out_unbr(buf, st->used);
	out_str(buf, " bytes\n  free          : ");
	out_unbr(buf, st->free_total);
	out_str(buf, " bytes\n  overhead      : ");
	out_unbr(buf, st->overhead);
	out_str(buf, " bytes (headers)\n  blocks        : ");
	out_unbr(buf, st->blocks);
	out_str(buf, "\n  largest free  : ");
	out_unbr(buf, st->free_largest);
	out_str(buf, " bytes\n  fragmentation : ");
	if (st->free_total == 0)
		out_unbr(buf, 0);
	else
		out_unbr(buf, 100 - (st->free_largest * 100 / st->free_total));
	out_str(buf, " %\n");
}

void	show_alloc_mem_ex(void)
{
	t_outbuf	buf;
	t_stats		st;
	t_zone		*zone;
	int			type;

	malloc_lock();
	ft_bzero(&st, sizeof(st));
	out_init(&buf, STDOUT_FILENO);
	out_str(&buf, "========== ft_malloc extended dump ==========\n");
	type = ZONE_TINY;
	while (type <= ZONE_LARGE)
	{
		zone = g_malloc.zones;
		while (zone)
		{
			if (zone->type == type)
				collect_zone(&buf, zone, &st);
			zone = zone->next;
		}
		type++;
	}
	print_summary(&buf, &st);
	out_flush(&buf);
	malloc_unlock();
}
