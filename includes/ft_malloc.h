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
** subject 指定の可視化関数。
** subject の表記は `void show_alloc_mem();` だが、C では () は
** 引数不定を意味するため、より厳格な (void) で宣言する。
*/
void	show_alloc_mem(void);

/* bonus: 16 進ダンプなどの拡張表示 */
void	show_alloc_mem_ex(void);

#endif
