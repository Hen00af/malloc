/* ************************************************************************** */
/*                                                                            */
/*   libft.h                                                                  */
/*                                                                            */
/*   ft_malloc から使用する最小限のユーティリティ群。                          */
/*                                                                            */
/*   重要な制約: このライブラリの関数は malloc(3) を一切呼んではならない。     */
/*   ft_malloc の内部から呼ばれるため、libc の malloc を使うと無限再帰、       */
/*   自前の malloc を使うと再入によるデッドロックになる。                     */
/*   出力はすべて write(2) 直叩き、作業領域はすべて呼び出し側のスタック。      */
/*                                                                            */
/* ************************************************************************** */

#ifndef LIBFT_H
# define LIBFT_H

# include <stddef.h>

/* ---- memory ---- */
void	*ft_memset(void *b, int c, size_t len);
void	ft_bzero(void *s, size_t n);
void	*ft_memcpy(void *dst, const void *src, size_t n);
void	*ft_memmove(void *dst, const void *src, size_t n);

/* ---- string ---- */
size_t	ft_strlen(const char *s);
int		ft_strcmp(const char *s1, const char *s2);
int		ft_strncmp(const char *s1, const char *s2, size_t n);

/* ---- output (write(2) ベース) ---- */
void	ft_putchar_fd(char c, int fd);
void	ft_putstr_fd(const char *s, int fd);
void	ft_putnbr_fd(long n, int fd);
void	ft_putunbr_fd(unsigned long n, int fd);
void	ft_puthex_fd(unsigned long n, int fd);
void	ft_putptr_fd(const void *p, int fd);

/* ---- conversion ---- */
unsigned long	ft_atoul(const char *s);

#endif
