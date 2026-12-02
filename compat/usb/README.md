# SM-G955N USB-C controller

The Korean Dream2 board connects the Samsung S2MM005 at address 0x33
to the secondary I²C adapter of USI9. Its I²C registers use a
big-endian 16-bit address and little-endian status words. The
[board fragment](g955n-s2mm005-status.dtsi) enables only that adapter
and the read-only status client.

Build the module against the exact configured ARM64 kernel directory:

```sh
make -C /path/to/kernel-build M="$PWD" ARCH=arm64 \
  CROSS_COMPILE=aarch64-linux-gnu- W=1 modules
```

The module uses the stock firmware function-state and low-power status
registers. With [CONFIG_TYPEC](../../config/mainline618-typec.fragment)
enabled, it also reports the port, partner and current roles through
`/sys/class/typec/`. The driver refreshes the firmware state on a
freezable workqueue and provides no userspace role setters.

The bus driver's diagnostic attribute remains available with or without
the Type-C class:

```sh
cat /sys/bus/i2c/drivers/g955n-s2mm005-status/*-0033/port_status
```

## DWC3 dual-role controller

The [kernel fragment](../../config/mainline618-usb-dual-role.fragment)
adds DWC3 dual-role and the platform xHCI driver. The
[board fragment](g955n-dwc3-dual-role.dtsi) registers the DWC3 role
switch and defaults to peripheral mode so the boot-time serial and
Ethernet gadget can start. Keep the Exynos USB DRD PHY built in for
that initramfs path. The Type-C class can continue to use the matching
module from the existing installation.

The [role-link fragment](g955n-s2mm005-role-switch.dtsi) connects the
S2MM005 connector to the DWC3 role switch. The status driver requests
device mode for a USB device attachment. Host mode requires a dry,
attached downstream-facing port and no reported VBUS shorts. In
`SNK_Ready` the powered dock supplies VBUS while the phone hosts USB.
When the phone is the power source, the driver requires a VBUS regulator
and rechecks the attachment after enabling it. The board leaves that
regulator unspecified, so host mode with a dock that expects the phone
to supply VBUS remains unavailable.

Apply [the USB2 PHY role patch](../../patches/mainline-6.18/0016-exynos8895-usb2-host-mode.patch)
after the Exynos PHY bring-up patches. DWC3 sets the USB2 D+/D− pulldowns
through the generic PHY host-mode callback. On a return to device mode
the PHY restores the boot-time device settings. The kernel fragment also
enables host-side HID, mass storage and USB Ethernet modules.

## DisplayPort Alt Mode bring-up

With the display dock connected, read the cached firmware DP Status
response and Attention message through the status driver's diagnostic
attribute:

```sh
cat /sys/bus/i2c/drivers/g955n-s2mm005-status/*-0033/dp_vdm_status
cat /sys/bus/i2c/drivers/g955n-s2mm005-status/*-0033/dp_vdm_negotiation
```

The negotiation snapshot reports the Discover Modes capability and the
Enter Mode and Configure acknowledgements. The validity flags identify
messages with the expected VDM header and object count. The
mailboxes can retain replies from earlier attachments. Compare successive
reads during a known plug/unplug sequence. The snapshot attributes only
read firmware state.

The root-only `dp_link_trial` attribute exercises live negotiation on
an attached, dry downstream-facing connection. Write `usb` to require
two-lane pin assignment D, which leaves lanes available for SuperSpeed
USB. Write `display` to try four-lane C or E, with D as a fallback when
neither is advertised. The driver verifies fresh firmware events and
DisplayPort ACKs, checks for HPD, and stops alternate mode at the end of
the bounded trial. A Configure ACK only qualifies the USB-C handshake.
An external display also requires AUX, main-link training, and scanout.

On SM-G955N, the Samsung tree ties the S2MM005 DisplayPort notification
to the controller at `0x11090000` and its PHY isolation control at PMU
offset `0x072c`. A native display path needs Type-C pin assignment and
HPD handling, the Exynos8895 PHY and AUX/link training, and a DRM output
backed by the external DECON route. The existing internal-panel connector
does not provide that route.
