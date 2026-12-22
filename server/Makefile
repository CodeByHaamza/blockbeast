# make            compile le serveur, le bot et le jeu en terminal
# make test       tests unitaires, avec détection d'erreurs mémoire
# make SANITIZE=thread|address   compile avec un détecteur

CC       ?= gcc
BUILD    ?= build
CFLAGS   += -std=c11 -D_GNU_SOURCE -Iinclude -O2 -g -Wall -Wextra -Wpedantic -Wshadow -Wconversion \
            -Wstrict-prototypes -Wformat=2 -Werror -MMD -MP -fstack-protector-strong
CPPFLAGS += -isystem $(shell pg_config --includedir)
LDLIBS   += -lpq -lcjson -lcrypto -lm -pthread

ifdef SANITIZE
CFLAGS   += -fsanitize=$(SANITIZE) -fno-omit-frame-pointer
LDFLAGS  += -fsanitize=$(SANITIZE)
endif

CORE   := auth blockchain config linebuf log rules
SERVER := $(CORE) db game session requests protocol console main
BOT    := linebuf log net rules bot
PLAY   := blockchain linebuf link net portraits rules screens term widgets play
TESTS  := $(patsubst tests/unit/%.c,$(BUILD)/%,$(wildcard tests/unit/test_*.c))

objects = $(addprefix $(BUILD)/,$(addsuffix .o,$(1)))

PROGRAMS := $(addprefix $(BUILD)/,blockbeast-server blockbeast-bot blockbeast)

all: $(PROGRAMS)

$(BUILD)/blockbeast-server: $(call objects,$(SERVER))
$(BUILD)/blockbeast-bot: $(call objects,$(BOT))
$(BUILD)/blockbeast: $(call objects,$(PLAY))
$(TESTS): $(BUILD)/%: $(BUILD)/%.o $(call objects,$(CORE) requests)

$(PROGRAMS) $(TESTS):
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<
$(BUILD)/%.o: tests/unit/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<
$(BUILD):
	mkdir -p $@

test:
	$(MAKE) BUILD=$(BUILD)/test SANITIZE=address,undefined run-tests

run-tests: $(TESTS)
	@set -e; for test in $^; do $$test; done

clean:
	rm -rf $(BUILD)

.PHONY: all test run-tests clean
.SECONDARY:
-include $(wildcard $(BUILD)/*.d)
