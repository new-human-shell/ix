MAKEFLAGS += -s

universal tiny network conveniences qemu-tiny qemu-network qemu-universal qemu-conveniences \
plan get update again run chroot iso clean distclean &:
	@args=$$(bin/goals $(MAKECMDGOALS)) || exit; set -- $$args; level=$${2-}; bin/mk "$${#level}" "$$1"
