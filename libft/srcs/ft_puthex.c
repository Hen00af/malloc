/* ************************************************************************** */
/*                                                                            */
/*   ft_puthex.c                                                              */
/*                                                                            */
/*   show_alloc_mem のアドレス表示に使う 16 進出力。                          */
/*                                                                            */
/* ************************************************************************** */

#include "libft.h"
#include <unistd.h>

/*
** 16 進数字表はローカルに置く。subject が許すグローバル変数は
** 「確保管理用 1 個」「スレッド安全用 1 個」だけなので、
** const であってもファイルスコープの名前付き変数は作らない。
*/
void	ft_puthex_fd(unsigned long n, int fd)
{
	const char	*digits = "0123456789ABCDEF";
	char		buf[16];
	int			i;

	i = 0;
	if (n == 0)
		buf[i++] = '0';
	while (n > 0)
	{
		buf[i++] = digits[n & 0xF];
		n >>= 4;
	}
	while (i-- > 0)
		ft_putchar_fd(buf[i], fd);
}

/*
** subject の表示例は "0xA0020" 形式（ゼロ埋めなし）。それに合わせる。
** NULL は 0x0 と出す。
*/
void	ft_putptr_fd(const void *p, int fd)
{
	ft_putstr_fd("0x", fd);
	ft_puthex_fd((unsigned long)p, fd);
}
