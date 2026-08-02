/* ************************************************************************** */
/*                                                                            */
/*   ft_malloc.h                                                              */
/*                                                                            */
/*   公開 API。システムの malloc(3) / free(3) / realloc(3) を置き換える。      */
/*   シグネチャは libc と完全に一致していなければならない。                   */
/*   一致していないと、再コンパイルなしの差し替え                             */
/*   (DYLD_INSERT_LIBRARIES / LD_PRELOAD) で ABI が壊れる。                    */
/*                                                                            */
/* ************************************************************************** */

#ifndef FT_MALLOC_H
# define FT_MALLOC_H

# include <stddef.h>

/*
** ==========================================================================
**  FT_MALLOC_INTERPOSE ── macOS で本当に差し替えるためのビルド変種
** ==========================================================================
**
** 通常ビルド (subject の成果物) は malloc / free / realloc / calloc を
** そのままの名前で公開する。プログラムがこのライブラリを直接リンクすれば
** それで置き換わる。Linux の LD_PRELOAD もこの形で機能する。
**
** ところが macOS 15 では DYLD_INSERT_LIBRARIES + DYLD_FORCE_FLAT_NAMESPACE で
** malloc を乗っ取れない (実測)。現行 dyld で確実なのは
** __DATA,__interpose セクションによる interposing だが、この仕組みには
** 制約がある:
**
**   interpose のタプルは (置換後, 置換対象) の組で、置換対象は
**   「リンク時に解決されたアドレス」でなければならない。
**   ところが自分の image が malloc を定義していると &malloc は
**   自分自身を指してしまい、タプルが自己参照になって何も起きない。
**   (実験で確認済み: 定義しない版は動き、定義する版は動かない)
**
** そこでこのマクロを定義してビルドした変種では実装の名前を ft_* にずらし、
** &malloc がシステムの malloc を指すようにする。
** 成果物は 2 つになるが、subject が要求する libft_malloc_$HOSTTYPE.so の
** 中身と挙動は一切変わらない。
*/
# ifdef FT_MALLOC_INTERPOSE
#  define malloc			ft_malloc
#  define free				ft_free
#  define realloc			ft_realloc
#  define calloc			ft_calloc
#  define malloc_size		ft_malloc_size
#  define malloc_good_size	ft_malloc_good_size
#  define malloc_usable_size	ft_malloc_usable_size
# endif

void	*malloc(size_t size);
void	free(void *ptr);
void	*realloc(void *ptr, size_t size);

/*
** calloc は subject の必須ではないが、実プログラムを差し替えて動かすには
** 事実上必須。calloc が libc 側に残ると、libc calloc が返した領域を
** 自前 free が受け取ることになり必ず壊れる。
** malloc / free / realloc / calloc は 1 つの実装で閉じている必要がある。
*/
void	*calloc(size_t count, size_t size);

/*
** 「このポインタに何バイト書き込んでよいか」を答える。
** subject には無いが、macOS では Objective-C ランタイムがこれを使って
** ポインタの健全性を検査しているため、用意しないと実プログラムが abort する。
** malloc を置き換えるなら、そのポインタについて答える関数もセットで
** 置き換えなければならない。
*/
# ifdef __APPLE__
size_t	malloc_size(const void *ptr);
size_t	malloc_good_size(size_t size);
# else
size_t	malloc_usable_size(void *ptr);
# endif

/*
** subject 指定の可視化関数。
** subject の表記は `void show_alloc_mem();` だが、C では () は
** 引数不定を意味するため、より厳格な (void) で宣言する。
*/
void	show_alloc_mem(void);

/* bonus: 16 進ダンプなどの拡張表示 */
void	show_alloc_mem_ex(void);

#endif
