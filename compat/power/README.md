# SM-G955N charger input detection

The MAX77865 charger at I²C address 0x69 reports the wired and wireless
input states in INT_OK. Its input status is independent of the fuel
gauge at 0x36 and of whether charging is in progress.

Build the module against the target kernel and include
[g955n-max77865-input.dtsi](g955n-max77865-input.dtsi) after the Dream2
board tree to autoload it. It publishes two Linux power supply devices
with read-only `online` and `status` properties and sends change
events on a freezable workqueue. It reads the controller's charging
status without accessing the interrupt latch or changing thresholds,
current limits or mode.

On a handset with a USB cable and no Qi charger, an explicit temporary
binding reported wired online and wireless offline. Ubuntu's UPower
reported the same values for both supply devices. The independent
charger status was 0xb in the low nibble of DTLS01, which the Samsung
driver classifies as discharging. A detected input alone does not
establish battery charging. Proposal 0148 connects the fuel gauge's
`status` property to the input driver's report using the power supply
framework. Wired status changes were verified in UPower.
Physical Qi charging still needs verification.

Proposal 0153 adds read-only `current_now` and `current_avg`
to the fuel-gauge device when the board DT supplies the current-sense
resistor value. The Korean revision 10 DT declares 10 milliohms.
The registers report signed net battery current. UPower can use the
current and voltage to report an energy rate even while the battery
is near full.

## Retained kernel console

The SM-G955N board can include `g955n-persistent-console.dtsi` on the
mainline pmsg layout. It divides the first 16 KiB of the existing RAM
reservation into an 8 KiB compressed crash record and an 8 KiB
console ring. The 16 KiB boot pmsg area keeps its fixed address
at 0x92004000, as expected by the recovery reader.

The kernel needs PSTORE, PSTORE_RAM, PSTORE_CONSOLE and PSTORE_PMSG,
which the current 6.18 configuration already enables. When Ubuntu
boots with this layout, inspect the previous console in
`/sys/fs/pstore/console-ramoops-0` or in its systemd-pstore archive.
The console may survive a reset even when the stopped kernel could
not write a crash record. Its small size retains the tail of console
output. The recovery boot trace still uses the original pmsg area.

## Exynos8895 CPU DVFS trial

The out-of-tree `g955n-acpm-dvfs-init.ko` is an explicit one-shot
qualification tool for the SM-G955N. Build it using the running
kernel's prepared ARM64 build directory.

```sh
make -C "$KDIR" M="$PWD/compat/power" ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- modules
```

The trial verifies the exact 23,552-byte Samsung
`exynos8895_acpm_dvfs.fw` from the matching kernel source. Supply
that file through the normal firmware search path. The firmware is
external to this repository and the trial. SHA-256 and the APM SRAM
layout are checked before activation.

Run the module without options for a read-only preflight. The
`activate=1` option replaces the boot plug-in using the Samsung
framework channel and reads the two CPU operating-point tables and
CMU clock registers. The separate `test_cpu_step=1` option requires
activation and an initial little-cluster rate of 1053 MHz. It
requests the validated 949 MHz entry, independently measures the
clock, and restores 1053 MHz. Samsung assigns both points the same
676 MHz minimum MIF constraint.

A successful one-shot run logs its result and returns `ECANCELED`.
Reboot after the trial to restore the original boot plug-in.

For an Ubuntu CPUFreq trial, merge
`config/mainline618-cpufreq-trial.fragment` into the 6.18 kernel
configuration and build the module against that image. Load the
module with `activate=1 register_cpufreq=1`. The userspace governor
starts at 1053 MHz. The shared policy for CPUs 0–3 exposes the two
verified rates. `scaling_setspeed` requests the transition and
`cpuinfo_cur_freq` reads the CMU clock. The policy returns to
1053 MHz for suspend and can accept both rates after resume.
Big-cluster control, wider frequency tables, automatic frequency
selection, thermal cooling and deeper CPU idle remain under test.

## Exynos8895 temperature monitor

Merge `config/mainline618-hwmon.fragment` and build against that kernel
with the command in the CPU DVFS section. The `g955n-tmu-hwmon.ko`
module binds only on the Korean Galaxy S8+. It claims the two TMU
register blocks and exposes nine calibrated CPU, GPU, and ISP probes via
`/sys/class/hwmon` and Ubuntu's `sensors` command. It relies on the
boot firmware's running TMU and reports unavailable readings when a
block is disabled or the calibration is invalid. It has no dependency
on loading the experimental ACPM DVFS firmware.

For boot-time use with this kernel, install the built module in
`/lib/modules/$(uname -r)/updates/`, run `depmod -a`, and add
`g955n_tmu_hwmon` to a file in `/etc/modules-load.d/`. Remove the
entry before restoring a kernel built without HWMON. This driver does
not configure trips or cooling policy.

The additional `include_big_cluster=1` option registers CPUs 4–7 at
962 or 1066 MHz alongside the little-cluster policy. The driver checks
both points against the firmware table and checks all four DDRPHY2X
clocks against the verified 1794 MHz MIF baseline. That rate meets both
Samsung MIF minimum constraints. ACPM requests from both policies are
serialized on the shared firmware channel. Both policies return to
their respective upper trial point for suspend.

## Automatic CPU frequency and cooling

Merge `config/mainline618-cpu-thermal.fragment` after CPUFreq and hwmon,
and include `g955n-cpu-thermal.dtsi` in the Korean board tree. The TMU
module preserves its hwmon interface and publishes two Linux thermal
zones. The A53 and Mongoose policies match CPU device-tree compatibles
because Linux can enumerate both types in an interleaved order. Linux
binds each thermal zone to the matching CPUFreq cooling device. The
trial uses the Korean revision 10 threshold of 76°C for the A53
cluster and 83°C for the Mongoose cluster, with 5°C hysteresis.

Build and install both modules against that kernel. Keep the
`g955n_tmu_hwmon` modules-load entry. Provision the checked firmware
from the handset's Samsung source and install both
`g955n-cpufreq.service` and `g955n-cpufreq.timer`. Disable any older
direct service enablement and enable the timer. The service starts
after the multi-user target, verifies the initial cluster clocks
before replacing the boot plug-in, and selects schedutil for the
two qualified operating points per cluster. Disable the timer before
restoring a kernel without thermal integration, and restore the
earlier hwmon module with that kernel.
