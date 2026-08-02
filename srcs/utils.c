/* ************************************************************************** */
/*                                                                            */
/*   utils.c                                                                  */
/*                                                                            */
/*   サイズ計算まわり。ここを間違えるとアライメント違反か                     */
/*   ページの無駄か、どちらかを踏む。                                         */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"
#include <unistd.h>

/*
** n を alignment の倍数に切り上げる。alignment は 2 の冪であることが前提。
**
**   (n + a - 1) & ~(a - 1)
**
** 除算・剰余を使わずビット演算で済むのが 2 の冪を選ぶ理由。
** malloc は 1 プロセスで数百万回呼ばれうるので、この差は効く。
**
** 注意: n が SIZE_MAX に近いと n + a - 1 が桁あふれして小さな値に化ける。
**       呼び出し側で必ず上限チェックをしてから渡すこと。
*/
size_t	align_up(size_t n, size_t alignment)
{
	return ((n + alignment - 1) & ~(alignment - 1));
}

/*
** ページサイズは環境依存。macOS/arm64 は 16384、Linux/x86-64 は 4096。
** ハードコードすると片方で必ず壊れるので実行時に問い合わせる。
**
** 毎回 syscall を呼ばないよう g_malloc にキャッシュする
** （getpagesize は vDSO 相当で軽いが、無駄は無駄）。
*/
static size_t	query_page_size(void)
{
#ifdef __APPLE__
	return ((size_t)getpagesize());
#else
	long	value;

	value = sysconf(_SC_PAGESIZE);
	if (value <= 0)
		return (4096);
	return ((size_t)value);
#endif
}

size_t	ft_page_size(void)
{
	if (g_malloc.page_size == 0)
		g_malloc.page_size = query_page_size();
	return (g_malloc.page_size);
}

/*
** 要求サイズをサイズクラスに振り分ける。
** 判定に使うのは「アライメント調整後のペイロードサイズ」であることに注意。
** 例: malloc(128) は調整後も 128 なので TINY。
**     malloc(121) は 128 に切り上がるのでやはり TINY。
*/
int	size_to_zone_type(size_t size)
{
	if (size <= TINY_MAX)
		return (ZONE_TINY);
	if (size <= SMALL_MAX)
		return (ZONE_SMALL);
	return (ZONE_LARGE);
}

size_t	max_payload_for(int type)
{
	if (type == ZONE_TINY)
		return (TINY_MAX);
	if (type == ZONE_SMALL)
		return (SMALL_MAX);
	return (0);
}

/*
** ゾーン 1 つの mmap サイズを求める。
**
** TINY / SMALL:
**   ヘッダ + 100 個分のブロック（ヘッダ込み）が入るサイズをページ切り上げ。
**   「最低 100 個収容」という subject 要求をそのまま式にしたもの。
**
** LARGE:
**   要求ごとに専用ゾーン。ヘッダ 2 つ分 + ペイロードをページ切り上げ。
**
** 桁あふれ対策: LARGE で巨大な payload を渡されると加算が一周して
** 小さな値になり、「確保成功したが領域が足りない」という最悪の壊れ方をする。
** ここで 0 を返し、呼び出し側にエラーとして扱わせる。
*/
size_t	zone_size_for(int type, size_t payload)
{
	size_t	overhead;
	size_t	need;

	if (type != ZONE_LARGE)
	{
		need = ZONE_HEADER_SIZE
			+ MIN_ALLOCS_PER_ZONE * (BLOCK_HEADER_SIZE + max_payload_for(type));
		return (align_up(need, ft_page_size()));
	}
	overhead = ZONE_HEADER_SIZE + BLOCK_HEADER_SIZE + ft_page_size();
	if (payload > (size_t)-1 - overhead)
		return (0);
	need = ZONE_HEADER_SIZE + BLOCK_HEADER_SIZE + payload;
	return (align_up(need, ft_page_size()));
}
