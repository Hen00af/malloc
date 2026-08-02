/* ************************************************************************** */
/*                                                                            */
/*   realloc.c                                                                */
/*                                                                            */
/*   3 段構え: その場で縮める → 後ろの空きを取り込んで伸ばす → 引っ越す。      */
/*   引っ越しは malloc + memcpy + free なので最も高い。極力避ける。            */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"
#include "libft.h"
#include <errno.h>

/*
** ==========================================================================
**  その場で縮める
** ==========================================================================
**
** 余った後ろを切り出して空きブロックにする。切り出した直後に
** さらに後ろが空きなら結合しておく (断片を残さない)。
**
** block は使用中なので size は「要求サイズ」。block_split は size を
** 容量として読むので、一時的に容量を書き戻してから呼ぶ必要がある。
** 最後に必ず requested で上書きすること。ここを忘れると
** show_alloc_mem が容量を表示するようになり、PR#5 の意図が壊れる。
*/
static void	shrink_in_place(t_zone *zone, t_block *block,
		size_t need, size_t requested)
{
	t_block	*rest;

	block->size = block_capacity(zone, block);
	rest = block_split(block, need);
	if (rest)
	{
		zone->free_bytes += rest->size;
		block_coalesce(zone, rest);
	}
	block->size = requested;
}

/*
** ==========================================================================
**  後ろの空きを取り込んで伸ばす
** ==========================================================================
**
** realloc で最も価値のある経路。これが効くと memcpy が丸ごと消える。
**
**   [used 100][free 500]  →  realloc(p, 400)
**   [used 400][free 200]     ポインタは変わらず、コピーも起きない
**
** 典型的な「配列を少しずつ伸ばす」ループで大きな差になる。
**
** 成功したら 1 を返す。呼び出し側が block->size に要求サイズを入れる。
*/
static int	try_grow_in_place(t_zone *zone, t_block *block, size_t need)
{
	t_block	*next;
	t_block	*rest;
	size_t	combined;

	next = block->next;
	if (!next || !next->is_free)
		return (0);
	combined = block_capacity(zone, block) + BLOCK_HEADER_SIZE + next->size;
	if (combined < need)
		return (0);
	zone->free_bytes -= next->size;
	block->next = next->next;
	if (next->next)
		next->next->prev = block;
	next->magic = 0;
	block->size = combined;
	rest = block_split(block, need);
	if (rest)
		zone->free_bytes += rest->size;
	return (1);
}

/*
** ==========================================================================
**  引っ越す
** ==========================================================================
**
** コピーするのは min(旧要求サイズ, 新サイズ) バイト。
** 容量ではなく要求サイズで測るのが正しい。容量分コピーすると
** 利用者が書いていない領域まで読むことになる。
**
** malloc が失敗したときに元のブロックを解放してはならない。
** C 規格の要求であり、これを破ると realloc 失敗時に
** 「元のデータも失われる」という回復不能な事故になる。
*/
static void	*realloc_move(t_block *block, size_t size)
{
	void	*fresh;
	size_t	copy;

	fresh = malloc_unlocked(size);
	if (!fresh)
		return (NULL);
	copy = block->size;
	if (copy > size)
		copy = size;
	ft_memcpy(fresh, block_payload(block), copy);
	free_unlocked(block_payload(block));
	return (fresh);
}

/*
** ==========================================================================
**  realloc()
** ==========================================================================
**
** realloc(NULL, size) は malloc(size) と等価 (C 規格)。
**
** realloc(ptr, 0) を特別扱いしていないのは、そのままで正しい結果になるから。
** adjust_size(0) は 16 を返すので「16 バイトへ縮小」として処理され、
** 有効なポインタが返る。実測した macOS の挙動 (非 NULL の 16 バイト領域)
** と一致する。NULL を返す実装だと、呼び出し側が確保失敗と誤認する。
**
** サイズクラスをまたぐ場合は必ず引っ越す。
** TINY ブロックをその場で 3000 バイトに伸ばせてしまうと、
** TINY ゾーンの中に SMALL サイズの確保が居座ることになり、
** subject の「TINY は N バイトゾーンに、SMALL は M バイトゾーンに」
** という区分が崩れる。
**
** 自分の管理外のポインタを渡された場合は NULL を返す。
** ここで malloc して返すと、利用者は「移動された」と思って元を使わなくなるが、
** 元の領域は他のアロケータのものなのでリークになる。何もしない方が安全。
*/
static void	*realloc_unlocked(void *ptr, size_t size)
{
	t_zone	*zone;
	t_block	*block;
	size_t	need;

	if (!ptr)
		return (malloc_unlocked(size));
	zone = zone_find(ptr);
	if (!zone)
		return (NULL);
	block = payload_block(ptr);
	if (!block_is_valid(zone, block) || block->is_free)
		return (NULL);
	need = adjust_size(size);
	if (need == 0)
		return (errno = ENOMEM, NULL);
	if (size_to_zone_type(need) == zone->type)
	{
		if (need <= block_capacity(zone, block))
			return (shrink_in_place(zone, block, need, size), ptr);
		if (try_grow_in_place(zone, block, need))
			return (block->size = size, ptr);
	}
	return (realloc_move(block, size));
}

void	*realloc(void *ptr, size_t size)
{
	void	*result;

	malloc_lock();
	debug_load();
	result = realloc_unlocked(ptr, size);
	if (result != ptr)
		debug_log("realloc (移動)", result, size);
	else
		debug_log("realloc (in-place)", result, size);
	malloc_unlock();
	return (result);
}
