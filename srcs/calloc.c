/* ************************************************************************** */
/*                                                                            */
/*   calloc.c                                                                 */
/*                                                                            */
/*   subject の必須ではないが、実プログラムの差し替えには事実上必須。          */
/*   calloc だけ libc 側に残ると、libc calloc が返した領域を                   */
/*   自前 free が受け取ることになり必ず壊れる。                               */
/*   malloc / free / realloc / calloc は 1 つの実装で閉じている必要がある。    */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"
#include "libft.h"
#include <errno.h>

/*
** 掛け算の桁あふれは calloc における古典的な脆弱性。
**
**   calloc(0x100000001, 0x10)  →  積が一周して 0x10 になる
**   → 16 バイトしか確保されていないのに、呼び出し側は
**     巨大な配列を確保したつもりで書き込む → ヒープ破壊
**
** 割り算で事前に判定する (積を計算してから確かめるのでは手遅れ)。
*/
static int	mul_overflows(size_t count, size_t size)
{
	if (count == 0 || size == 0)
		return (0);
	return (count > (size_t)-1 / size);
}

/*
** ゼロ埋めの最適化:
**
** mmap 直後の領域はカーネルが必ずゼロ埋めしている (他プロセスの残骸が
** 見えると情報漏洩になるためのセキュリティ要件)。したがって
** 「一度も使われていない領域」を返すときの ft_bzero は完全な無駄。
**
** LARGE はこの条件を満たすことが構造的に保証されている:
**   - alloc_large は必ず zone_create = 新規 mmap を通る (malloc.c)
**   - LARGE ゾーンは空になった時点で必ず munmap される (free.c)
**   → LARGE ゾーンが再利用されることはなく、ペイロードは常に新品
**
** TINY / SMALL のゾーンは使い回すため、解放済みブロックには前の
** 利用者のデータが残っている。こちらは省略できない。
**
** 注意: この最適化は上記 2 つの実装上の性質に依存している。
**       alloc_large がゾーンを使い回すよう変更されたら、ここも直すこと。
*/
void	*calloc(size_t count, size_t size)
{
	size_t	total;
	void	*ptr;

	if (mul_overflows(count, size))
		return (errno = ENOMEM, NULL);
	total = count * size;
	ptr = malloc(total);
	if (!ptr)
		return (NULL);
	/*
	** MallocPreScribble が有効なとき、malloc は領域を 0xAA で塗っている。
	** その場合はゼロ埋めを省略できない。省略すると calloc が
	** 0xAA まみれの領域を返し、デバッグ機能自体がバグの原因になる。
	*/
	if (g_malloc.debug.pre_scribble
		|| size_to_zone_type(adjust_size(total)) != ZONE_LARGE)
		ft_bzero(ptr, total);
	return (ptr);
}
