obj-m += lgpio.o

# Path to your custom kernel source for the Pi
KDIR := /home/studentas/apps/linux
PWD  := $(CURDIR)

ARCH := arm
CROSS_COMPILE := /home/studentas/x-tools/armv7-rpi2-linux-gnueabihf/bin/armv7-rpi2-linux-gnueabihf-

all:
	$(MAKE) -C $(KDIR) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) ARCH=$(ARCH) CROSS_COMPILE=$(CROSS_COMPILE) M=$(PWD) clean
