/* ************************************************************************** */
/*                                                                            */
/*   malloc_size.c                                                            */
/*                                                                            */
/*   「確保済みブロックの実容量を問い合わせる」API。                           */
/*                                                                            */
/*   subject には書かれていないが、macOS で実プログラムを差し替えるには        */
/*   必須だと実測で判明した。Objective-C ランタイムがクラス構造体の            */
/*   健全性検査に malloc_size を使っており、これを用意しないと:                */
/*                                                                            */
/*     objc: realized class ... has corrupt data pointer:                     */
/*           malloc_size(0x1022bc380) = 0                                     */
/*     abort                                                                  */
/*                                                                            */
/*   となって落ちる。原因は、我々が返したポインタに対して libSystem 側の       */
/*   malloc_size が呼ばれ、「自分の管理下にない」ため 0 を返すこと。           */
/*   malloc を置き換えるなら、そのポインタについて答える関数も                 */
/*   セットで置き換えなければならない。                                       */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"

/*
** 自分の管理下にないポインタには 0 を返す。これがシステム実装の約束事で、
** 呼び出し側 (objc ランタイムなど) はこの 0 を「不正なポインタ」の
** シグナルとして使っている。
**
** 返すのは要求サイズではなく実容量。malloc_size の意味は
** 「このポインタに対して実際に何バイト書き込んでよいか」なので、
** アライメント切り上げや分割見送りで余分に付いてきた分も含めてよい。
*/
static size_t	usable_size(const void *ptr)
{
	t_zone	*zone;
	t_block	*block;
	size_t	size;

	if (!ptr)
		return (0);
	malloc_lock();
	zone = zone_find((void *)ptr);
	if (!zone)
		return (malloc_unlock(), 0);
	block = payload_block((void *)ptr);
	if (!block_is_valid(zone, block) || block->is_free)
		return (malloc_unlock(), 0);
	size = block_capacity(zone, block);
	malloc_unlock();
	return (size);
}

#ifdef __APPLE__

size_t	malloc_size(const void *ptr)
{
	return (usable_size(ptr));
}

/*
** malloc_good_size(n) は「n バイト要求したとき実際に確保される量」を
** 事前に知るための関数。確保はしない。
** 呼び出し側が「どうせ切り上がるなら最初から大きめに要求しよう」と
** 判断するために使う。
*/
size_t	malloc_good_size(size_t size)
{
	size_t	need;

	need = adjust_size(size);
	if (need == 0)
		return (0);
	return (need);
}

#else

size_t	malloc_usable_size(void *ptr)
{
	return (usable_size(ptr));
}

#endif
