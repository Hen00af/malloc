/* ************************************************************************** */
/*                                                                            */
/*   test_thread.c                                                            */
/*                                                                            */
/*   bonus のスレッド安全性と fork 安全性。                                   */
/*                                                                            */
/*   各スレッドは確保した領域を自分の ID で塗り、次にその領域を触るとき        */
/*   先頭バイトが自分の ID のままかを検査する。同じ領域が 2 スレッドに         */
/*   貸し出されていれば必ず検出される。                                       */
/*                                                                            */
/* ************************************************************************** */

#include "invariants.h"
#include <pthread.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

#define NTHREAD	8
#define NITER	20000

static volatile int	g_stop = 0;

static void	*spinner(void *arg)
{
	void	*ptr;

	(void)arg;
	while (!g_stop)
	{
		ptr = malloc(64);
		free(ptr);
	}
	return (NULL);
}

static void	*worker(void *arg)
{
	long			id;
	void			*slot[32];
	unsigned		seed;
	int				i;
	int				k;
	size_t			n;
	unsigned char	*bytes;

	id = (long)arg;
	memset(slot, 0, sizeof(slot));
	seed = (unsigned)id * 7919 + 13;
	i = 0;
	while (i < NITER)
	{
		seed = seed * 1103515245 + 12345;
		k = (seed >> 16) % 32;
		n = ((seed >> 8) % 1500) + 1;
		if (slot[k])
		{
			bytes = slot[k];
			if (bytes[0] != (unsigned char)id)
				return ((void *)1);
			free(slot[k]);
		}
		slot[k] = malloc(n);
		if (slot[k])
			memset(slot[k], (int)id, n);
		i++;
	}
	i = 0;
	while (i < 32)
		free(slot[i++]);
	return (NULL);
}

static int	test_concurrent(void)
{
	pthread_t	th[NTHREAD];
	void		*result;
	long		i;
	int		bad;

	printf("\n[1] %d スレッド x %d 回の並行 malloc/free\n", NTHREAD, NITER);
	bad = 0;
	i = 0;
	while (i < NTHREAD)
	{
		pthread_create(&th[i], NULL, worker, (void *)i);
		i++;
	}
	i = 0;
	while (i < NTHREAD)
	{
		pthread_join(th[i], &result);
		if (result)
			bad = 1;
		i++;
	}
	printf("  %-52s %s\n", "領域の重なりなし", bad ? "FAIL" : "OK");
	printf("  %-52s %s\n", "不変条件",
		check_invariants("thread") ? "FAIL" : "OK");
	return (bad || check_invariants("thread"));
}

/*
** fork の瞬間に別スレッドが malloc の中でロックを保持していると、
** 子プロセスには「ロックされたままの mutex」と「それを解放するはずの
** 存在しないスレッド」が残る。pthread_atfork が無いとここで固まる。
*/
static int	test_fork(void)
{
	pthread_t	th;
	pid_t		pid;
	int			status;
	int			ok_children;
	int			i;
	void		*ptr;

	printf("\n[2] malloc 稼働中の fork を 20 回\n");
	pthread_create(&th, NULL, spinner, NULL);
	usleep(10000);
	ok_children = 0;
	i = 0;
	while (i < 20)
	{
		pid = fork();
		if (pid == 0)
		{
			ptr = malloc(128);
			memset(ptr, 1, 128);
			free(ptr);
			_exit(ptr ? 0 : 1);
		}
		waitpid(pid, &status, 0);
		if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
			ok_children++;
		i++;
	}
	g_stop = 1;
	pthread_join(th, NULL);
	printf("  %-52s %s (%d/20)\n", "子プロセスがデッドロックしない",
		ok_children == 20 ? "OK" : "FAIL", ok_children);
	return (ok_children != 20);
}

int	main(void)
{
	int	fail;

	printf("========== ft_malloc thread tests ==========\n");
	fail = test_concurrent();
	fail += test_fork();
	printf("\n===========================================\n");
	if (fail == 0)
		printf("すべて成功\n");
	else
		printf("失敗あり\n");
	return (fail != 0);
}
