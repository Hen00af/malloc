# ****************************************************************************
#
#   Makefile
#
#   成果物:  libft_malloc_$(HOSTTYPE).so   (実体)
#            libft_malloc.so               (上記へのシンボリックリンク)
#
# ****************************************************************************

# ---------------------------------------------------------------------------
#  HOSTTYPE
#
#  subject 指定。環境変数が空または未定義なら `uname -m`_`uname -s` を使う。
#  ifeq ($(HOSTTYPE),) は「未定義」と「空文字列」の両方を拾う。
#  この環境では arm64_Darwin になる。
# ---------------------------------------------------------------------------
ifeq ($(HOSTTYPE),)
	HOSTTYPE := $(shell uname -m)_$(shell uname -s)
endif

NAME		:= libft_malloc_$(HOSTTYPE).so
LINK		:= libft_malloc.so

# ---------------------------------------------------------------------------
#  ツールチェイン
# ---------------------------------------------------------------------------
CC			:= cc

#  -fPIC     : 共有ライブラリの必須要件。ロード先アドレスが実行のたびに
#              変わる (ASLR) ため、絶対アドレスを埋め込んだコードは使えない。
#
#  -fno-builtin-* : コンパイラは malloc/free/calloc/realloc を組み込み関数と
#              みなして「malloc した直後に free するなら両方消す」といった
#              最適化をする。自前実装の中でそれをやられると挙動が変わるので
#              組み込み扱いを無効化する。
CFLAGS		:= -Wall -Wextra -Werror -fPIC \
			   -fno-builtin-malloc -fno-builtin-free \
			   -fno-builtin-realloc -fno-builtin-calloc

# ---------------------------------------------------------------------------
#  libft
#  (INCLUDES より先に定義する。:= は即時展開なので順序が意味を持つ)
# ---------------------------------------------------------------------------
LIBFT_DIR	:= libft
LIBFT		:= $(LIBFT_DIR)/libft.a

INCLUDES	:= -Iincludes -I$(LIBFT_DIR)/includes

# ---------------------------------------------------------------------------
#  ソース
# ---------------------------------------------------------------------------
SRCS_DIR	:= srcs
OBJS_DIR	:= objs

SRCS		:= state.c \
			   utils.c \
			   zone.c \
			   block.c \
			   malloc.c \
			   free.c \
			   realloc.c \
			   calloc.c \
			   output.c \
			   show_alloc_mem.c \
			   lock.c \
			   debug.c \
			   show_alloc_mem_ex.c \
			   malloc_size.c

OBJS		:= $(addprefix $(OBJS_DIR)/, $(SRCS:.c=.o))
DEPS		:= $(OBJS:.o=.d)

# ---------------------------------------------------------------------------
#  差し替え専用の変種 (macOS)
#
#  macOS 15 では DYLD_INSERT_LIBRARIES + DYLD_FORCE_FLAT_NAMESPACE で
#  malloc を乗っ取れない (実測)。現行 dyld で確実なのは
#  __DATA,__interpose による interposing だが、この仕組みは
#  「自分の image が malloc を定義していると &malloc が自己参照になる」
#  という制約を持つ。
#  そこで実装の名前を ft_* にずらした変種を別途ビルドする。
#  subject の成果物 $(NAME) の中身と挙動は一切変わらない。
# ---------------------------------------------------------------------------
PRELOAD		:= libft_malloc_preload_$(HOSTTYPE).so
PRELOAD_LINK := libft_malloc_preload.so
PRE_DIR		:= objs_preload
PRE_SRCS	:= $(SRCS) interpose.c
PRE_OBJS	:= $(addprefix $(PRE_DIR)/, $(PRE_SRCS:.c=.o))
PRE_DEPS	:= $(PRE_OBJS:.o=.d)

# ---------------------------------------------------------------------------
#  リンク
#
#  macOS では clang の -shared は -dynamiclib と同義で MH_DYLIB を作る。
#  (-bundle で作ると DYLD_INSERT_LIBRARIES で読み込めないので使わない)
#  install_name を成果物名にしておくと差し替え時の解決が予測可能になる。
# ---------------------------------------------------------------------------
UNAME_S		:= $(shell uname -s)
ifeq ($(UNAME_S),Darwin)
	LDFLAGS	:= -shared -Wl,-install_name,$(NAME)
else
	LDFLAGS	:= -shared -Wl,-soname,$(NAME)
endif
LDLIBS		:= -lpthread

.PHONY: all clean fclean re preload test

# ---------------------------------------------------------------------------
#  2 段構成にしている理由
#
#  libft のビルド要否は libft/Makefile が判断する。親がそれを phony 依存で
#  引きずると「libft は最新なのに毎回再リンクされる」ことになり、
#  subject の "re-link only if necessary" に反する。
#  先に子 make を完走させ、確定した libft.a のタイムスタンプを見て
#  親のリンク要否を判定する。
# ---------------------------------------------------------------------------
all:
	@$(MAKE) --no-print-directory -C $(LIBFT_DIR)
	@$(MAKE) --no-print-directory $(NAME) $(LINK)

# ---------------------------------------------------------------------------
#  再コンパイル・再リンクは必要なときだけ
#  (subject: "It must recompile and re-link the program only if necessary")
#
#  -MMD -MP が生成する .d をインクルードすることで、ヘッダを変更したときにも
#  依存する .o だけが作り直される。
# ---------------------------------------------------------------------------
$(NAME): $(OBJS) $(LIBFT)
	@$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LIBFT) $(LDLIBS)
	@echo "built: $@"

$(LINK): $(NAME)
	@ln -sf $(NAME) $(LINK)
	@echo "link : $(LINK) -> $(NAME)"

$(OBJS_DIR)/%.o: $(SRCS_DIR)/%.c
	@mkdir -p $(OBJS_DIR)
	@$(CC) $(CFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

-include $(DEPS)

# ---------------------------------------------------------------------------
#  preload 変種
# ---------------------------------------------------------------------------
preload:
	@$(MAKE) --no-print-directory -C $(LIBFT_DIR)
	@$(MAKE) --no-print-directory $(PRELOAD) $(PRELOAD_LINK)

$(PRELOAD): $(PRE_OBJS) $(LIBFT)
	@$(CC) -shared -Wl,-install_name,$(PRELOAD) -o $@ $(PRE_OBJS) \
		$(LIBFT) $(LDLIBS)
	@echo "built: $@"

$(PRELOAD_LINK): $(PRELOAD)
	@ln -sf $(PRELOAD) $(PRELOAD_LINK)
	@echo "link : $(PRELOAD_LINK) -> $(PRELOAD)"

$(PRE_DIR)/%.o: $(SRCS_DIR)/%.c
	@mkdir -p $(PRE_DIR)
	@$(CC) $(CFLAGS) -DFT_MALLOC_INTERPOSE $(INCLUDES) -MMD -MP -c $< -o $@

-include $(PRE_DEPS)

# ---------------------------------------------------------------------------
#  テスト
# ---------------------------------------------------------------------------
test: all preload
	@$(MAKE) --no-print-directory -C test run

# `make $(NAME)` を単体で叩かれたとき用のフォールバック
$(LIBFT):
	@$(MAKE) --no-print-directory -C $(LIBFT_DIR)

clean:
	@$(MAKE) --no-print-directory -C $(LIBFT_DIR) clean
	@$(MAKE) --no-print-directory -C test clean
	@rm -rf $(OBJS_DIR) $(PRE_DIR)

fclean: clean
	@$(MAKE) --no-print-directory -C $(LIBFT_DIR) fclean
	@rm -f $(NAME) $(LINK) $(PRELOAD) $(PRELOAD_LINK)

re: fclean all
