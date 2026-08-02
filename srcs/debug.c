/* ************************************************************************** */
/*                                                                            */
/*   debug.c                                                                  */
/*                                                                            */
/*   bonus: デバッグ用環境変数。システム malloc の同名変数に倣う。            */
/*                                                                            */
/*     MallocScribble=1     解放時に 0x55 で埋める                            */
/*                          → use-after-free が即座に露見する                 */
/*     MallocPreScribble=1  確保時に 0xAA で埋める                            */
/*                          → 未初期化領域の読み出しが露見する                */
/*     MallocVerbose=1      全操作を stderr に記録する                        */
/*     MallocDumpAtExit=1   プロセス終了時に show_alloc_mem_ex を出す         */
/*                          → 解放漏れの検出                                  */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"
#include "libft.h"
#include <unistd.h>

/*
** <stdlib.h> を include すると malloc の宣言が二重になりうるので
** 必要な 1 つだけを自分で宣言する。
** getenv は environ を走査するだけで確保を行わないため、
** malloc の内部から呼んでも自己再入しない。
*/
extern char	*getenv(const char *name);

static int	env_flag(const char *name)
{
	char	*value;

	value = getenv(name);
	if (!value || value[0] == '\0')
		return (0);
	return (!(value[0] == '0' && value[1] == '\0'));
}

/*
** 設定の読み込みは最初の 1 回だけ。
** ロックを保持した状態で呼ばれるので、二重初期化の心配はない。
*/
void	debug_load(void)
{
	if (g_malloc.debug.loaded)
		return ;
	g_malloc.debug.loaded = 1;
	g_malloc.debug.scribble = env_flag("MallocScribble");
	g_malloc.debug.pre_scribble = env_flag("MallocPreScribble");
	g_malloc.debug.verbose = env_flag("MallocVerbose");
	g_malloc.debug.dump_at_exit = env_flag("MallocDumpAtExit");
}

/*
** 確保直後の領域を 0xAA で埋める。
** 「確保したメモリは 0 で初期化されている」という誤った前提に依存した
** コードを炙り出すのが目的。実際 mmap 直後の領域はゼロなので、
** 何もしないとその前提が通ってしまい、ゾーン再利用時に初めて壊れる。
*/
void	debug_scribble_fresh(void *ptr, size_t size)
{
	if (g_malloc.debug.pre_scribble)
		ft_memset(ptr, SCRIBBLE_FRESH, size);
}

/*
** 解放する領域を 0x55 で埋める。
** use-after-free でポインタを読み出すと 0x5555555555555555 になり、
** 参照した瞬間に SEGV する = バグが解放地点の近くで露見する。
** 埋めないと、その領域が再利用されるまで古い値が読めてしまい、
** 「動いているように見えるが時々壊れる」最悪の状態になる。
*/
void	debug_scribble_freed(void *ptr, size_t size)
{
	if (g_malloc.debug.scribble)
		ft_memset(ptr, SCRIBBLE_FREED, size);
}

/*
** 操作ログ。stdout ではなく stderr に出す。
** 標準出力を解析するプログラムに差し込んでも壊さないため。
*/
void	debug_log(const char *op, void *ptr, size_t size)
{
	t_outbuf	buf;

	if (!g_malloc.debug.verbose)
		return ;
	out_init(&buf, STDERR_FILENO);
	out_str(&buf, "[ft_malloc] ");
	out_str(&buf, op);
	out_str(&buf, " ptr=");
	out_ptr(&buf, ptr);
	out_str(&buf, " size=");
	out_unbr(&buf, size);
	out_str(&buf, "\n");
	out_flush(&buf);
}

/*
** プロセス終了時のダンプ。destructor 属性でライブラリのアンロード時に走る。
** 解放漏れを見つける用途。atexit ではなく destructor を使うのは、
** atexit の登録が確保を伴う可能性があるため。
*/
__attribute__((destructor))
static void	debug_dump_at_exit(void)
{
	if (g_malloc.debug.dump_at_exit)
		show_alloc_mem_ex();
}
