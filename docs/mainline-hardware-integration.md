# SM-G955N mainline hardware integration

Live baseline on 2026-11-25: Ubuntu 24.04.5 LTS with
`6.18.0-g955n-usb-r100-vpn2`, the corrected speaker DTB, and
the integrated BCM4773 transport, the shared MAX77865 haptic
and RGB LED drivers, native microSD host registration, and MAX77865
input detection in UPower, the S3NRN82 on Linux NFC, and ADPD143
optical acquisition through IIO.
Older Samsung 4.4 evidence is in [VALIDATION.md](VALIDATION.md);
it does not qualify a device on the current mainline boot.

| Hardware | Current Ubuntu path and evidence | Remaining live verification or integration |
| --- | --- | --- |
| OLED, GPU and touch | The built-in DSI connector is connected and the active GNOME Wayland process holds the DECON KMS card and Panfrost render node. The FTS8CD56 driver restores scanning for existing evdev consumers after reset. A held evdev file remained active across RTC-woken s2idle. | Physical touch and GNOME touch login after sleep, rotation, and sustained rendering. |
| Panel brightness and ambient light | Standard SensorProxy reports live light changes in lux. The Linux backlight starts before GDM. The packaged GNOME power service exposes the ambient toggle, and its brightness requests use a native verified five-step transition for large changes. | Controlled external light changes and optical luminance. |
| Buttons and sensors | GPIO keys are registered. The BCM4773 exposes acceleration, light, proximity, gyroscope, magnetic field, pressure, temperature and steps through IIO. Ubuntu SensorProxy sees acceleration, light and proximity, and serves magnetic heading to GeoClue through the standard Compass API. | Physical button/wake, rotation, near/far transition, gyroscope and magnetometer scale and axes, physical compass calibration, and a walking trial. |
| Audio | PCM 0 is the MAX98506 bottom speaker and remains the default PipeWire output after the GPH3 DT correction. Standard matches the bottom-speaker test tones in microphone capture. Voice uses PCM 2 for the receiver and PCM 1 for capture, and passed PipeWire duplex after RTC wake. | Verify receiver audibility on the retained build and test playback, jack detection and microphone with a headset attached. |
| Wi-Fi and Bluetooth | The BCM4361 reconnected automatically after both reboot and RTC-woken s2idle. Ubuntu Noble index downloads over Wi-Fi succeeded, including a response at 5745 MHz. Both Wi-Fi bands detected access points. BlueZ discovery received 24 LE reports, and earlier LE advertising start and stop passed before and after s2idle. | Pair with a peer, transfer GATT data, verify Bluetooth audio and exercise both Wi-Fi bands. |
| Battery and charging | UPower reports MAX77865 voltage, capacity, and the charger state. With USB connected at 99%, it showed fully charged and later discharging as the hardware state changed on the same boot. The Qi input was offline. | Verify actual charging power and additional transitions on wired and Qi supplies. |
| CPU power and thermals | Standard hwmon reports nine CPU, GPU and ISP temperatures. Both CPU clusters use schedutil at boot and automatically cap their two verified frequency points through the generic Linux thermal framework. The CPU masks follow DT compatibility. | Qualify wider operating points, more thermal-throttle states and deeper idle states. |
| USB and storage | USB Ethernet carried authenticated traffic at USB high speed. The Type-C class reports an S2MM005 device-role, power-sink connection. Ubuntu boots from internal UFS. The microSD host registers. CMD8 and CMD55 time out with both identification clock gates disabled and the expected slot pin settings. Samsung-based recovery on the same handset also detected the tray without enumerating media. | Verify USB host mode, accessory operation and VBUS control. Test microSD with known-good media and verify Ubuntu filesystem read and write. |
| Location | GeoClue starts the BCM4773 GNSS receiver on demand and receives checksum-valid NMEA over a private Unix socket. The packaged GeoClue client also received a coarse network estimate. | Qualify outdoor satellite reports, a GNSS position fix and the effect of orbit assistance. |
| LTE | Excluded from the current hardware qualification at the owner’s request. | Deferred. |
| Cameras, flash and iris sensor | Both cameras send BG10 frames over V4L2 and YUY2 frames through regular Ubuntu PipeWire clients, including after RTC-woken s2idle. The front V4L2 format is 1632×918 after removing four leading embedded rows. The rear selects the C3 raw path. The Ubuntu camera portal discovers the cameras. The AK7371 lens accepted manual V4L2 focus commands during rear PipeWire capture after RTC wake. White torch control uses the Linux LED class. | Qualify optical focus and both cameras against an illuminated scene, sandboxed app streaming after consent, rear autofocus, flash strobe, iris and visible torch output. |
| NFC | The S3NRN82 binds to the Linux NFC class at boot. Generic netlink device-up completed CORE_RESET and CORE_INIT, discovery started and stopped, and power-down succeeded. The sequence passed with the shared LDO39 supply, including after s2idle and an ordinary reboot. It also passed while optical acquisition was active. Ubuntu applications can power the adapter and control discovery through the on-demand neard D-Bus service. An ordinary desktop account passed this sequence before and after RTC-woken s2idle. | Verify reading and writing a physical tag. |
| Optical heart-rate sensor | The ADPD143 exposes buffered red and infrared intensity through Linux IIO. Both S2DOS03 optical supplies turn on only during acquisition. After boot and same-boot s2idle, the optical FIFO continued delivering samples when NFC released the shared I²C rail. LDO39 turned off after both clients released it. | Qualify measurements on a physical target and physiological processing. |
| Fingerprint | The Korean revision 10 stock DT describes a NAMSAN VFS8xxx at chip select zero of USI0, marked secure-mode. That controller is disabled in the current 6.18 DT. | Establish the supported sensor transport and a libfprint driver, then verify GNOME enrollment and unlock. |
| Haptics and LEDs | The haptic actuator exposes force feedback through Linux input. The accelerometer detected vibration and confirmed it stopped. Haptics and the three Linux LED class devices ran alongside the BCM4773 hub before and after s2idle. | Measure LED light output and connect desktop notification policies if supported. |

The live Linux 6.18 boot uses the [mainline GNSS relay](../compat/gnss/README.md)
with the same GeoClue interface as the earlier Samsung 4.4 setup. The two
sockets have separate kernel conditions. Network-based location remains
enabled alongside the receiver.

## BCM4773 sensor and GNSS transport

The Samsung sources under `drivers/sensorhub/brcm/bbdpl/` and
`ssp_bbd.c` establish the dependency on the Broadcom location-hub
daemon. Kernel SSP requests go through `bbd_send_packet()` to
`/dev/bbd_sensor`. Samsung's `lhd` daemon wraps the requests as RPC and
uses `/dev/ttyBCM` to send them over SPI/SSI. The downstream worker
services pending outbound bytes independently of the high-level
`HOST_REQ` input used for pending receive data. A passive wait for
`HOST_REQ` with no BBD client cannot qualify sensor startup.

The [experimental Linux transport](../compat/gnss/ssi/) implements bounded
SSI reads and writes. On-device tests covered power ownership and
idle I/O. The BBD WHOAMI request was transmitted with the Korean revision 10
power gate correctly muxed, but no reply was received. The existing board
daemon requires `ttyBCM`, `bbd_control`, `bbd_sensor`, `bbd_patch`, and
the board power controls before it starts. The first functional test
should exercise the ordinary SSP chip-ID request through the same
transport. Then qualify sensor measurements independently from NMEA or
satellite status before exposing either source to the Ubuntu desktop.

A same-device #58 startup reached `ESW:READY` and returned chip ID 0x55
after the vendor daemon read the original patch and transferred it on
ttyBCM. On 6.18, the opt-in patch reader and inbound control messages
passed separate endpoint tests. The opt-in `ttyBCM` stream also transferred
a 315-byte query across multiple SSI frames with the revision 10 power pin
configured. With the legacy daemon power controls connected, the original
daemon exchanged bytes with the hub. Its initial autobaud sync timed
out while the source clock stayed too high. A controller trial programmed
the USI8 divider and matched the first #58 replies.
[Proposal 0140](../patches/proposals/0140-mainline-sm-g955n-bcm4773-usi8-clock.patch)
applies that clock correction to the kernel and board DT.
[Proposal 0141](../patches/proposals/0141-mainline-sm-g955n-bcm4773-short-spi-delays.patch)
avoids tick-rounded delays during short transfers. The integrated handset
image automatically starts the original daemon using the mainline systemd
unit. Two boots reached ready and the SSP probe returned chip ID 0x55
over the integrated driver. Acceleration, illuminance and proximity
go through standard IIO to Ubuntu's packaged SensorProxy. Simultaneous
stationary readings and D-Bus detection passed. Physical rotation,
near/far transitions, other sensor measurements and a satellite fix
remain unverified.
