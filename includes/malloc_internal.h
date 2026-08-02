/* ************************************************************************** */
/*                                                                            */
/*   malloc_internal.h                                                        */
/*                                                                            */
/*   内部データ構造と定数。この 1 枚に設計のすべてが載っている。               */
/*                                                                            */
/* ************************************************************************** */

#ifndef MALLOC_INTERNAL_H
# define MALLOC_INTERNAL_H

# include <stddef.h>
# include <stdint.h>
# include <pthread.h>
# include "ft_malloc.h"

/*
** ==========================================================================
**  1. アライメント
** ==========================================================================
**
** malloc が返すアドレスは「どんな型を置いても正しく整列している」必要がある。
** arm64 / x86-64 では __int128 や SIMD 型が 16 バイト境界を要求するため、
** システム malloc も 16 バイト境界を返している（下位 4 bit が常に 0）。
**
** _Alignof(max_align_t) は 8 と報告されるが、それを信じて 8 にすると
** __int128 を置いた瞬間に境界違反になる。実測に合わせて 16 を採る。
*/
# define ALIGNMENT				16

/*
** ==========================================================================
**  2. サイズクラスの閾値（subject の n と m）
** ==========================================================================
**
** ページサイズ 16384 の環境で、TINY ゾーンがちょうど 1 ページに収まるよう
** TINY_MAX を選んである（詳細は docs 第B章）。
**
**   TINY  : 1        .. 128   bytes
**   SMALL : 129      .. 1024  bytes
**   LARGE : 1025     ..       bytes  → 要求ごとに個別 mmap
*/
# define TINY_MAX				128
# define SMALL_MAX				1024

/*
** subject 要求: 「各ゾーンは最低 100 個の確保を収容できること」。
** 1 回の mmap システムコールを 100 回の malloc で償却するという意味。
*/
# define MIN_ALLOCS_PER_ZONE	100

/*
** ==========================================================================
**  3. ゾーンの種別
** ==========================================================================
*/
typedef enum e_zone_type
{
	ZONE_TINY = 0,
	ZONE_SMALL = 1,
	ZONE_LARGE = 2
}	t_zone_type;

/*
** ==========================================================================
**  4. ブロックヘッダ
** ==========================================================================
**
** 各確保領域の直前に置くメタデータ。malloc が返すのはこのヘッダの直後。
**
**     +----------------+---------------------------+
**     | t_block (32B)  | payload (size bytes)      |
**     +----------------+---------------------------+
**     ^                ^
**     block            malloc の戻り値
**
** サイズが 32 バイト（16 の倍数）であることが重要。
** ゾーン先頭がページ境界（16 の倍数）→ ヘッダ 48 → ブロックヘッダ 32 と
** 積み上げても、ペイロード開始位置は常に 16 の倍数に保たれる。
**
** next / prev はゾーン内のブロックを「アドレス昇順」で繋ぐ。
** アドレス順に並んでいるからこそ、free 時に前後の空きブロックとの結合
** (coalescing) が O(1) でできる。
*/
typedef struct s_block
{
	size_t			size;
	struct s_block	*next;
	struct s_block	*prev;
	int				is_free;
	int				magic;
}	t_block;

/*
** ==========================================================================
**  5. ゾーンヘッダ
** ==========================================================================
**
** 1 回の mmap で取得した連続領域 1 つ分。
**
**     +---------------+----------+---------+----------+---------+
**     | t_zone (48B)  | blk hdr  | payload | blk hdr  | payload |
**     +---------------+----------+---------+----------+---------+
**     ^ mmap が返したアドレス（ページ境界）
**
** 不変条件: ゾーンの領域はヘッダを除いて必ずブロックで完全に覆われている。
**           隙間は存在しない。空き領域は「free フラグの立ったブロック」
**           として表現される。
**           この不変条件のおかげで、走査・分割・結合がすべて素直に書ける。
**
** total_size は munmap に必要。mmap はページ切り上げをしてくれるが、
** munmap には「どこから何バイト」を自分で渡さなければならない。
*/
typedef struct s_zone
{
	struct s_zone	*next;
	struct s_zone	*prev;
	t_block			*blocks;
	size_t			total_size;
	size_t			free_bytes;
	int				type;
	int				magic;
}	t_zone;

/*
** ヘッダサイズは定数として持つ（毎回 sizeof を書くとアライメント調整を
** 忘れやすい）。構造体を変更したときに気づけるよう静的表明を置く。
*/
# define BLOCK_HEADER_SIZE		32
# define ZONE_HEADER_SIZE		48

_Static_assert(sizeof(t_block) == BLOCK_HEADER_SIZE,
	"t_block は 32 バイトでなければならない (ペイロードの 16B 境界が崩れる)");
_Static_assert(sizeof(t_zone) == ZONE_HEADER_SIZE,
	"t_zone は 48 バイトでなければならない (ペイロードの 16B 境界が崩れる)");
_Static_assert(BLOCK_HEADER_SIZE % ALIGNMENT == 0, "block header misaligned");
_Static_assert(ZONE_HEADER_SIZE % ALIGNMENT == 0, "zone header misaligned");

/*
** 破壊検出用のマジックナンバー。free() に渡されたポインタが本当に
** 自分の管理下にあるかの一次判定に使う（確定判定はゾーン走査）。
** 「いかなる場合も segfault / UB を起こすな」への備え。
*/
# define BLOCK_MAGIC			0x424C4B00
# define ZONE_MAGIC				0x5A4E4500

/*
** ==========================================================================
**  6. グローバル状態
** ==========================================================================
**
** subject が許すグローバル変数は
**   - 確保管理用     : 1 個
**   - スレッド安全用 : 1 個
** の計 2 個だけ。
**
** そこで管理情報はすべて 1 つの構造体にまとめる。
** ページサイズやデバッグ設定を個別のグローバルにすると即座に違反する。
*/
typedef struct s_state
{
	t_zone	*zones;
	size_t	page_size;
	size_t	max_alloc;
	int		initialized;
}	t_state;

extern t_state			g_malloc;
extern pthread_mutex_t	g_malloc_lock;

/*
** ==========================================================================
**  7. 内部関数
** ==========================================================================
*/

/* utils.c */
size_t	align_up(size_t n, size_t alignment);
size_t	ft_page_size(void);
int		size_to_zone_type(size_t size);
size_t	zone_size_for(int type, size_t payload);
size_t	max_payload_for(int type);

/* zone.c — mmap / munmap を呼ぶのはここだけ */
t_zone	*zone_create(int type, size_t payload);
void	zone_destroy(t_zone *zone);
int		zone_contains(t_zone *zone, void *ptr);

/* block.c — ゾーン内部の切り分け */
void	*block_payload(t_block *block);
t_block	*payload_block(void *ptr);
t_block	*block_find_free(t_zone *zone, size_t size);
t_block	*block_split(t_block *block, size_t size);
t_block	*block_alloc_in_zone(t_zone *zone, size_t size);

#endif
