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
