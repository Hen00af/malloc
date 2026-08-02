/* ************************************************************************** */
/*                                                                            */
/*   test_replace.c                                                           */
/*                                                                            */
/*   ブラックボックステスト。ft_malloc の存在を一切知らない普通のプログラム。  */
/*   これを差し替えて実行し、システム malloc のときと同じ結果になるかを見る。  */
/*                                                                            */
/*   意図的に libc 経由の間接的な確保 (strdup, snprintf) を混ぜてある。        */
/*   自前 malloc だけを置き換えて libc の中の確保が元のままだと、              */
/*   「libc が確保した領域を自前 free が受け取る」ことになり必ず壊れる。       */
/*                                                                            */
/* ************************************************************************** */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int	main(void)
{
	char	**v;
	char	*big;
	int		i;
	int		ok;

	v = malloc(sizeof(char *) * 100);
	i = 0;
	while (i < 100)
	{
		v[i] = malloc(64);
		snprintf(v[i], 64, "entry-%03d", i);
		i++;
	}
	v = realloc(v, sizeof(char *) * 200);
	while (i < 200)
		v[i++] = strdup("from-strdup");
	ok = (!strcmp(v[0], "entry-000") && !strcmp(v[99], "entry-099")
			&& !strcmp(v[199], "from-strdup"));
	printf("配列の内容: %s\n", ok ? "OK" : "FAIL");
	big = calloc(1, 1000000);
	printf("1MB calloc がゼロ埋め: %s\n",
		big[0] == 0 && big[999999] == 0 ? "OK" : "FAIL");
	free(big);
	i = 0;
	while (i < 200)
		free(v[i++]);
	free(v);
	printf("完走\n");
	return (!ok);
}
