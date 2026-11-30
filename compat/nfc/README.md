# SM-G955N NFC

The Korean Dream2 board connects the S3NRN82 to USI10 HSI2C26,
address 0x27. VEN is active low. The other output is sampled for
firmware mode at startup and reused as WAKE in normal mode. Linux
must keep it low when enabling the controller, then assert it after
power-up. The Samsung PMU supplies the external reference on CLKOUT1.
The shared 1.8 V I/O rail was enabled by firmware in the tested boot.

## Transport trial

The reset-only device tree fragment is for an explicit lab test.
Writing `1` to its root-only `core_reset` attribute sends
CORE_RESET with Keep Configuration. Writing `wake` repeats the
same transaction with the additional post-enable wake signal. This
test keeps the radio inactive, restores the clock register bits and
switches the controller off after the attempt.

The first handset test received an address NACK. Two attempts with
the wake signal succeeded, reporting status 0 and NCI 1.0. The handset
returned to the verified Ubuntu boot without the temporary driver.

## Linux NFC transport

Enable the trial kernel configuration fragment and build the modules
against that kernel. Include `g955n-s3nrn82.dtsi` after the USI10
fragment. This selects the normal NCI transport through the kernel's
NFC class. The reference clock is enabled only while the NCI device
is open, with no firmware download hooks. The diagnostic and NCI
fragments are alternative bindings for one physical device.

The driver keeps the IRQ masked until the first successful write and
checks READY before reading. It uses a level interrupt so a second
pending frame can still wake the reader without another rising edge.
With it, the Linux NFC generic netlink interface powered the controller
up, started and stopped discovery, and powered it down. The same
sequence passed after s2idle and an ordinary reboot. The physical
tag path still needs a known tag and has yet to be qualified.

## Shared NFC and optical I/O supply

Include the USI10 fragment before the S3NRN82 and ADPD143 fragments
and apply the SM-G955N LDO39 ACPM provider patch. The board describes
both consumers of the 1.8 V rail explicitly. The NFC driver holds
the supply while the controller is open. ADPD143 holds its own
reference during probe and buffered capture. Removing either
reference leaves the supply on if the other device is active.

The provider verifies the stock LDO39 voltage selector before
registration and changes only its enable-mode bits. Older DTBs
without the VDDIO supplies still bind, using their inherited rail
state.

## Linux NFC applications on Ubuntu 24.04

The optional neard backend exposes the controller through the upstream
`org.neard` system D-Bus API. Ubuntu 24.04 on the handset did not have a
neard package candidate. Build the pinned [upstream v0.20 release](https://github.com/linux-nfc/neard/tree/7118668bc92fe15a8ff5e4067abd5e1622524f03)
on ARM64 Ubuntu 24.04 using `compat/nfc/build-neard.sh SOURCE OUTPUT`. The build requires
Git, Autoconf, Autoconf Archive, Automake, Libtool, GNU Make, pkg-config, the C toolchain
and the development packages for GLib, D-Bus, libnl-3 and libnl-genl-3.

Pass the resulting binary to `scripts/build_rootfs.py` with
`--mainline618 --nfc-daemon OUTPUT` and the matching kernel module set.
A fresh build installs the runtime libraries from Ubuntu. Finalizing an
existing build requires those libraries to be present. The builder checks
the ARM64 binary and release in the image. D-Bus
starts the daemon on demand. The `ubuntu` desktop user can manage the
adapter through the standard API. Adapter power and repeated polling
are disabled at startup. Clients request initiator polling when needed
and stop polling before releasing the adapter.

This build enables the NFC Forum tag plugins. Peer-to-peer and
embedded Secure Element operation require separate integration and
qualification.
