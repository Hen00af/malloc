/* ************************************************************************** */
/*                                                                            */
/*   output.c                                                                 */
/*                                                                            */
/*   出力バッファ。printf が使えないので自前で持つ。                          */
/*                                                                            */
/*   バッファの実体は呼び出し側のスタックに置く (t_outbuf を値で宣言して       */
/*   アドレスを渡す)。static なバッファにするとファイルスコープ変数が          */
/*   増え、subject の「グローバルは 2 個まで」に抵触する。                     */
/*   スタックならスレッドごとに別実体になるという利点もある。                 */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"
#include "libft.h"
#include <unistd.h>

void	out_init(t_outbuf *buf, int fd)
{
	buf->len = 0;
	buf->fd = fd;
}

void	out_flush(t_outbuf *buf)
{
	if (buf->len == 0)
		return ;
	write(buf->fd, buf->data, buf->len);
	buf->len = 0;
}

/*
** 1 文字ずつ write していると 100 ブロックの表示で数百回の syscall になる。
** 溜めてから一括で出す。溢れそうなら先に吐く。
*/
static void	out_char(t_outbuf *buf, char c)
{
	if (buf->len == OUTBUF_SIZE)
		out_flush(buf);
	buf->data[buf->len++] = c;
}

void	out_str(t_outbuf *buf, const char *s)
{
	while (*s)
		out_char(buf, *s++);
}

void	out_unbr(t_outbuf *buf, size_t n)
{
	char	tmp[20];
	int		i;

	i = 0;
	if (n == 0)
		tmp[i++] = '0';
	while (n > 0)
	{
		tmp[i++] = (char)('0' + (n % 10));
		n /= 10;
	}
	while (i-- > 0)
		out_char(buf, tmp[i]);
}

/*
** subject の表示例は "0xA0020" 形式。大文字・ゼロ埋めなし。
*/
void	out_ptr(t_outbuf *buf, void *p)
{
	const char		*digits = "0123456789ABCDEF";
	char			tmp[16];
	unsigned long	n;
	int				i;

	n = (unsigned long)p;
	i = 0;
	out_str(buf, "0x");
	if (n == 0)
		tmp[i++] = '0';
	while (n > 0)
	{
		tmp[i++] = digits[n & 0xF];
		n >>= 4;
	}
	while (i-- > 0)
		out_char(buf, tmp[i]);
}
