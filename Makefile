ix := tiny network universal conveniences   plan get update again run chroot \
      iso clean distclean
MAKEFLAGS += -s
.PHONY: $(ix)
$(ix) &: ; @bin/mk $(MAKECMDGOALS)
