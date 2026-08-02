# ****************************************************************************
#
#   libft/Makefile
#
#   ft_malloc から静的リンクされる補助ライブラリ。
#   共有ライブラリ (.so) に取り込むため -fPIC が必須。
#   位置独立でないオブジェクトは .so にリンクできない。
#
# ****************************************************************************

NAME		:= libft.a

CC			:= cc
CFLAGS		:= -Wall -Wextra -Werror -fPIC
INCLUDES	:= -Iincludes

SRCS_DIR	:= srcs
OBJS_DIR	:= objs

SRCS		:= ft_mem.c \
			   ft_str.c \
			   ft_put.c \
			   ft_puthex.c \
			   ft_atoul.c

OBJS		:= $(addprefix $(OBJS_DIR)/, $(SRCS:.c=.o))
DEPS		:= $(OBJS:.o=.d)

.PHONY: all clean fclean re

all: $(NAME)

$(NAME): $(OBJS)
	@ar rcs $@ $(OBJS)
	@echo "libft: $@"

$(OBJS_DIR)/%.o: $(SRCS_DIR)/%.c
	@mkdir -p $(OBJS_DIR)
	@$(CC) $(CFLAGS) $(INCLUDES) -MMD -MP -c $< -o $@

-include $(DEPS)

clean:
	@rm -rf $(OBJS_DIR)

fclean: clean
	@rm -f $(NAME)

re: fclean all
