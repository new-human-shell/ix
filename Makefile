words := tiny network universal conveniences   plan run chroot iso again clean
MAKEFLAGS += -s
.PHONY: $(words)
$(words) &: ; @etc/mk $(MAKECMDGOALS)
