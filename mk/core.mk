CORE_TEST := $(B)/core/test_core

$(CORE_TEST): $(CORE_SRCS) $(CORE_HDRS) tests/core/test_core.c | $(B)/core
	$(Q)cc -std=c99 -O1 -g -Wall -Wextra -Isrc/core -o $@ tests/core/test_core.c $(filter-out src/core/main_stub.c,$(CORE_SRCS)) tests/core/plat_null.c -lm

$(B)/core:
	$(Q)mkdir -p $@

.PHONY: test-core
test-core: $(CORE_TEST)
	$(Q)$(CORE_TEST)
