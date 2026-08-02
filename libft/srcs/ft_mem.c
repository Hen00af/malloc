/* ************************************************************************** */
/*                                                                            */
/*   ft_mem.c                                                                 */
/*                                                                            */
/*   バイト列操作。realloc のコピー、calloc のゼロ埋め、                       */
/*   デバッグ機能のスクリブルから使う。                                       */
/*                                                                            */
/* ************************************************************************** */

#include "libft.h"

void	*ft_memset(void *b, int c, size_t len)
{
	unsigned char	*p;
	size_t			i;

	p = (unsigned char *)b;
	i = 0;
	while (i < len)
		p[i++] = (unsigned char)c;
	return (b);
}

void	ft_bzero(void *s, size_t n)
{
	ft_memset(s, 0, n);
}

void	*ft_memcpy(void *dst, const void *src, size_t n)
{
	unsigned char		*d;
	const unsigned char	*s;
	size_t				i;

	if (dst == src || n == 0)
		return (dst);
	d = (unsigned char *)dst;
	s = (const unsigned char *)src;
	i = 0;
	while (i < n)
	{
		d[i] = s[i];
		i++;
	}
	return (dst);
}

/*
** realloc がブロックを移動する場合、新旧の領域は重ならない。
** それでも memmove を用意しておくのは、in-place 縮小・拡張のように
** 将来同一ゾーン内で領域をずらす実装に切り替えたとき安全側に倒すため。
*/
void	*ft_memmove(void *dst, const void *src, size_t n)
{
	unsigned char		*d;
	const unsigned char	*s;

	if (dst == src || n == 0)
		return (dst);
	d = (unsigned char *)dst;
	s = (const unsigned char *)src;
	if (d < s)
		return (ft_memcpy(dst, src, n));
	while (n-- > 0)
		d[n] = s[n];
	return (dst);
}
