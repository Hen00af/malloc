/* ************************************************************************** */
/*                                                                            */
/*   interpose.c                                                              */
/*                                                                            */
/*   FT_MALLOC_INTERPOSE ビルドでのみコンパイルされる。                        */
/*   macOS の dyld に「システムの malloc を呼ぼうとしたら                      */
/*   代わりにこっちを呼べ」と指示するための表。                                */
/*                                                                            */
/* ************************************************************************** */

#ifdef __APPLE__

/*
** ft_malloc.h は include しない。
** あのヘッダは FT_MALLOC_INTERPOSE 下で malloc を ft_malloc に置換するため、
** ここで読むと <stdlib.h> の malloc 宣言まで巻き添えで改名され、
** &malloc がシステムの malloc を指さなくなる。
** このファイルでは「システム側の名前」と「自分側の名前」を
** 両方そのまま見えている必要がある。
*/
# include <stdlib.h>
# include <stddef.h>
# include <malloc/malloc.h>

void	*ft_malloc(size_t size);
void	ft_free(void *ptr);
void	*ft_realloc(void *ptr, size_t size);
void	*ft_calloc(size_t count, size_t size);
size_t	ft_malloc_size(const void *ptr);
size_t	ft_malloc_good_size(size_t size);

/*
** dyld が読む interpose タプル。
** 構造体の中身は (置換後の関数, 置換対象の関数) の 2 ポインタ。
**
** __DATA,__interpose に置くことが決まり事。dyld はこのセクションを
** image のロード時 (= 我々の constructor が走るより前) に読むため、
** 実行時に中身を書き換えることはできない。だからこそ「置換対象」は
** リンク時に確定していなければならず、malloc を自分で定義していると
** 自己参照になって機能しない。
*/
typedef struct s_interpose
{
	const void	*replacement;
	const void	*replacee;
}	t_interpose;

__attribute__((used))
static const t_interpose	g_interposers[]
	__attribute__((section("__DATA,__interpose"))) = {
{(const void *)&ft_malloc, (const void *)&malloc},
{(const void *)&ft_free, (const void *)&free},
{(const void *)&ft_realloc, (const void *)&realloc},
{(const void *)&ft_calloc, (const void *)&calloc},
{(const void *)&ft_malloc_size, (const void *)&malloc_size},
{(const void *)&ft_malloc_good_size, (const void *)&malloc_good_size}
};

#endif
