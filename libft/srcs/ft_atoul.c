/* ************************************************************************** */
/*                                                                            */
/*   ft_atoul.c                                                               */
/*                                                                            */
/*   デバッグ用環境変数の数値解析。libc の strtoul は locale 経由で           */
/*   malloc を呼ぶ可能性があるため自前で持つ。                                */
/*                                                                            */
/* ************************************************************************** */

#include "libft.h"

unsigned long	ft_atoul(const char *s)
{
	unsigned long	n;

	n = 0;
	if (!s)
		return (0);
	while (*s == ' ' || (*s >= '\t' && *s <= '\r'))
		s++;
	while (*s >= '0' && *s <= '9')
	{
		if (n > (unsigned long)-1 / 10)
			return ((unsigned long)-1);
		n *= 10;
		if (n > (unsigned long)-1 - (unsigned long)(*s - '0'))
			return ((unsigned long)-1);
		n += (unsigned long)(*s - '0');
		s++;
	}
	return (n);
}
