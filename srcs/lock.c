/* ************************************************************************** */
/*                                                                            */
/*   lock.c                                                                   */
/*                                                                            */
/*   bonus: マルチスレッド対応。                                              */
/*                                                                            */
/*   ゾーンリストとブロックリストは全スレッドで共有される 1 本の構造なので、   */
/*   保護しなければ以下が普通に起きる:                                        */
/*                                                                            */
/*     - 2 スレッドが同じ空きブロックを見つけて両方に返す (領域の二重貸し)     */
/*     - 連結リストの付け替え中に他スレッドが辿って途中のポインタを読む       */
/*     - free_bytes の read-modify-write が競合して会計が壊れる               */
/*                                                                            */
/* ************************************************************************** */

#include "malloc_internal.h"

void	malloc_lock(void)
{
	pthread_mutex_lock(&g_malloc_lock);
}

void	malloc_unlock(void)
{
	pthread_mutex_unlock(&g_malloc_lock);
}

/*
** ==========================================================================
**  fork(2) 対策
** ==========================================================================
**
** マルチスレッドのプロセスで fork すると、子プロセスには
** fork を呼んだスレッドしか複製されない。
**
** もし fork の瞬間に別スレッドが malloc の中でロックを保持していると、
** 子プロセスには「ロックされたままの mutex」と「それを解放するはずの
** 存在しないスレッド」が残る。子が最初に malloc を呼んだ瞬間に
** 永久にブロックする。再現性が低く極めて追いにくいバグになる。
**
** pthread_atfork で
**   fork 直前 : ロックを取る (誰も malloc の途中にいない状態を作る)
**   fork 直後 : 親子の両方で解放する
** とすることで、子は必ず「解放済みの mutex」を受け取る。
**
** 登録はライブラリのロード時に 1 回だけ行う。constructor 属性を使うのは、
** 「最初の malloc の中で登録する」設計にすると、登録処理自体が
** malloc を呼んだ場合に再入するため。
*/
static void	lock_before_fork(void)
{
	pthread_mutex_lock(&g_malloc_lock);
}

static void	unlock_after_fork(void)
{
	pthread_mutex_unlock(&g_malloc_lock);
}

__attribute__((constructor))
static void	malloc_register_atfork(void)
{
	pthread_atfork(lock_before_fork, unlock_after_fork, unlock_after_fork);
}
