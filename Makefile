ix := tiny network universal conveniences  plan get run chroot iso again clean
MAKEFLAGS += -s
.PHONY: $(ix)
$(ix) &: ; @bin/mk $(MAKECMDGOALS)
