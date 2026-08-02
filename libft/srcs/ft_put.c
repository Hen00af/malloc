/* ************************************************************************** */
/*                                                                            */
/*   ft_put.c                                                                 */
/*                                                                            */
/*   write(2) だけで作った出力関数群。                                        */
/*   printf を使えない理由: glibc/libSystem の printf は内部で malloc を呼ぶ。 */
/*   自前 malloc の中から printf を呼ぶと自分自身に再入して壊れる。           */
/*                                                                            */
/* ************************************************************************** */

#include "libft.h"
#include <unistd.h>

void	ft_putchar_fd(char c, int fd)
{
	write(fd, &c, 1);
}

void	ft_putstr_fd(const char *s, int fd)
{
	if (!s)
		return ;
	write(fd, s, ft_strlen(s));
}

void	ft_putunbr_fd(unsigned long n, int fd)
{
	char	buf[20];
	int		i;

	i = 0;
	if (n == 0)
		buf[i++] = '0';
	while (n > 0)
	{
		buf[i++] = (char)('0' + (n % 10));
		n /= 10;
	}
	while (i-- > 0)
		ft_putchar_fd(buf[i], fd);
}

void	ft_putnbr_fd(long n, int fd)
{
	if (n < 0)
	{
		ft_putchar_fd('-', fd);
		ft_putunbr_fd((unsigned long)(-(n + 1)) + 1, fd);
		return ;
	}
	ft_putunbr_fd((unsigned long)n, fd);
}
