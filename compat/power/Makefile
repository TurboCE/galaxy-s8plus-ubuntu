# SPDX-License-Identifier: GPL-2.0-only
obj-m := g955n-max77865-input.o g955n-acpm-dvfs-init.o
ifneq ($(filter y m,$(CONFIG_HWMON)),)
obj-m += g955n-tmu-hwmon.o
endif
