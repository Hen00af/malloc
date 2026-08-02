# ****************************************************************************
#
#   test/Makefile
#
#   2 種類のテストを作る。
#
#     ホワイトボックス : ../srcs を直接リンクし、内部構造の不変条件を検査する
#     ブラックボックス : ft_malloc を知らない普通のプログラム。差し替えて動かす
#
# ****************************************************************************

CC			:= cc
CFLAGS		:= -Wall -Wextra -Werror -g
INCLUDES	:= -I. -I../includes -I../libft/includes

SRCS_DIR	:= ../srcs
LIBFT		:= ../libft/libft.a

# interpose.c は preload 変種専用なので除く
LIB_SRCS	:= $(filter-out $(SRCS_DIR)/interpose.c, $(wildcard $(SRCS_DIR)/*.c))

WHITEBOX	:= test_core test_thread
BLACKBOX	:= test_replace

.PHONY: all clean run

all: $(WHITEBOX) $(BLACKBOX)

test_core: test_core.c invariants.h $(LIB_SRCS) $(LIBFT)
	@$(CC) $(CFLAGS) $(INCLUDES) -o $@ test_core.c $(LIB_SRCS) $(LIBFT) -lpthread

test_thread: test_thread.c invariants.h $(LIB_SRCS) $(LIBFT)
	@$(CC) $(CFLAGS) $(INCLUDES) -o $@ test_thread.c $(LIB_SRCS) $(LIBFT) -lpthread

# ft_malloc を一切参照しない。差し替え検証用
test_replace: test_replace.c
	@$(CC) $(CFLAGS) -o $@ test_replace.c

$(LIBFT):
	@$(MAKE) --no-print-directory -C ../libft

run: all
	@./run_tests.sh

clean:
	@rm -f $(WHITEBOX) $(BLACKBOX)
	@rm -rf *.dSYM
