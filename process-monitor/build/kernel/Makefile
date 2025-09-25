# Kbuild for out-of-tree module
obj-m += my_driver.o

# Convenience targets if you want to build directly in this dir:
# (CMake vẫn sẽ gọi make -C /lib/modules/$(uname -r)/build M=<src>/kernel modules)
all:
	$(MAKE) -C /lib/modules/$(shell uname -r)/build M=$(PWD) modules

clean:
	$(MAKE) -C /lib/modules/$(shell uname -r)/build M=$(PWD) clean
