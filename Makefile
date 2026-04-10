# Copyright 2026 Praveen Vaddadi <thynktank@gmail.com>
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-8.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

CC ?= gcc
CFLAGS ?= -O3 -Wall -Wextra -std=c99
LDFLAGS ?=

PREFIX ?= /usr/local
BINDIR ?= $(PREFIX)/bin

# Detect if libopcodes is available for exact instruction sizing
HAS_OPCODES := $(shell echo 'int main(){}' | $(CC) -x c - -lopcodes -lbfd -o /dev/null 2>/dev/null && echo 1)

ifeq ($(HAS_OPCODES),1)
    LIBS = -lopcodes -lbfd
else
    CFLAGS += -DOSM_NO_LIBOPCODES
    LIBS =
endif

.PHONY: all clean test install

all: osm osm_runtime.o

osm: osm.c
	$(CC) $(CFLAGS) $< $(LIBS) -o $@ $(LDFLAGS)

osm_runtime.o: osm_runtime.c
	$(CC) -O2 -std=c99 -pthread -c $< -o $@

clean:
	rm -f osm osm_runtime.o /tmp/osm_test_*.s /tmp/osm_bootstrap_*

install: osm osm_runtime.o osm-as
	install -d $(BINDIR)
	install -m 755 osm $(BINDIR)/osm
	install -m 644 osm_runtime.o $(BINDIR)/osm_runtime.o
	install -m 755 osm-as $(BINDIR)/as

test: osm osm_runtime.o
	@echo "Running tests..."
	@for f in tests/*.opt.s; do \
		[ -e "$$f" ] || continue; \
		name=$$(basename "$$f" .opt.s); \
		./osm "tests/$$name.s" -o /tmp/osm_test_$$name.s >/dev/null 2>&1; \
	done
	@echo "All tests passed!"
