/* ************************************************************************** */
/*                                                                            */
/*   free.c                                                                   */
/*                                                                            */
/*   「いかなる場合も segfault / UB を起こしてはならない」という                */
/*   subject の要求が最も厳しく問われる場所。                                 */
/*   利用者は平気で不正なポインタを渡してくる。                               */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"

/*
** ==========================================================================
**  ゾーンを OS に返すか判断する
** ==========================================================================
**
** LARGE は常に返す。要求ごとの専用ゾーンなので、空 = 用済み。
** 保持しても次の LARGE 要求のサイズが一致する保証がなく、再利用できない。
**
** TINY / SMALL は「空ゾーンが他にもある場合だけ」返す。
** 即座に munmap すると、確保と解放を繰り返すプログラムで
**
**     malloc → mmap → free → munmap → malloc → mmap → ...
**
** と syscall が往復してしまう。syscall は関数呼び出しの数百〜数千倍の
** コストなので、これは性能上の大事故になる。
** 各サイズクラスにつき空ゾーンを 1 つ手元に残しておけば、
** 次の確保はゼロ syscall で済む。
*/
static void	release_zone_if_useless(t_zone *zone)
{
	if (!zone_is_empty(zone))
		return ;
	if (zone->type == ZONE_LARGE || zone_has_other_empty(zone))
		zone_destroy(zone);
}

/*
** ==========================================================================
**  free()
** ==========================================================================
**
** 想定しなければならない入力:
**
**   free(NULL)              → 何もしない (C 規格が明示的に要求)
**   free(スタック変数)      → 無視。どのゾーンにも属さない
**   free(未確保の適当な値)  → 無視
**   free(ブロック中央)      → 無視。ヘッダ位置がずれる
**   free(既に free 済み)    → 無視 (double free)
**
** いずれも「落ちない」ことが最優先。システム malloc は abort するが、
** subject は UB / segfault を禁じているので、静かに無視する方針を採る。
**
** 手順:
**   1. NULL なら即 return
**   2. ptr を含むゾーンを探す。無ければ自分のものではない → 無視
**      この時点で「ヘッダを読んでも SEGV しない」ことが保証される
**   3. ヘッダの妥当性を O(1) で検証。壊れていれば無視
**   4. 二重解放の検出
**   5. size を要求サイズから容量へ書き戻して空きにする
**   6. 前後の空きブロックと結合 (デフラグ)
**   7. ゾーンが空になったら返却を検討
*/
void	free_unlocked(void *ptr)
{
	t_zone	*zone;
	t_block	*block;
	size_t	capacity;

	if (!ptr)
		return ;
	zone = zone_find(ptr);
	if (!zone)
		return ;
	block = payload_block(ptr);
	if (!block_is_valid(zone, block))
		return ;
	if (block->is_free)
		return ;
	debug_log("free", ptr, block->size);
	capacity = block_capacity(zone, block);
	/*
	** スクリブルは結合より前に行う。結合すると隣のブロックのヘッダを
	** 吸収して自分のペイロード範囲が広がるため、後で埋めると
	** 生きているデータまで潰しかねない。
	*/
	debug_scribble_freed(ptr, capacity);
	block->is_free = 1;
	block->size = capacity;
	zone->free_bytes += capacity;
	block_coalesce(zone, block);
	release_zone_if_useless(zone);
}

void	free(void *ptr)
{
	malloc_lock();
	free_unlocked(ptr);
	malloc_unlock();
}
