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
| OLED, GPU and touch | The built-in DSI connector is connected and the active GNOME Wayland process holds the DECON KMS card and Panfrost render node. STMFTS registers a touchscreen. | Brightness control, physical touch and rotation after sleep, and sustained rendering. |
| Panel brightness and ambient light | Standard SensorProxy reports live light changes in lux. The Linux backlight starts before GDM and passed GNOME manual and stepped ambient requests. Post-s2idle brightness writes verified the calibrated S6E3HA6 register profiles. | Controlled changes in external light, optical luminance, and validation with the packaged automatic-brightness service. |
| Buttons and sensors | GPIO keys are registered. The BCM4773 exposes acceleration, light, proximity, gyroscope, magnetic field, pressure, temperature and steps through IIO. Ubuntu SensorProxy sees acceleration, light and proximity, and serves magnetic heading to GeoClue through the standard Compass API. | Physical button/wake, rotation, near/far transition, gyroscope and magnetometer scale and axes, physical compass calibration, and a walking trial. |
| Audio | PCM 0 is the MAX98506 bottom speaker and remains the default PipeWire output after the GPH3 DT correction. PCM 1 is the microphone and PCM 2 the receiver. Bottom playback and microphone capture were verified acoustically. | Exercise receiver/voice and headset routes through actual playback and recording. |
| Wi-Fi and Bluetooth | BlueZ previously received 21 distinct live LE reports. With a temporary GATT application, the controller accepted LE advertising start and stop before and after s2idle. Authenticated SSH also worked over the restored Wi-Fi link. | Bluetooth pairing, GATT data and audio with a peer, and Wi-Fi two-band checks on this build. |
| Battery and charging | UPower reports MAX77865 voltage, capacity, and the charger state. With USB connected at 99%, it showed fully charged and later discharging as the hardware state changed on the same boot. The Qi input was offline. | Verify actual charging power and additional transitions on wired and Qi supplies. |
| USB and storage | USB Ethernet carried authenticated queries at USB high speed. The standard Linux Type-C class reports the S2MM005 partner with the handset in USB device and power-sink roles. The installed Ubuntu filesystem boots from internal UFS. | USB host and accessory operation, Type-C role switching and VBUS control. The microSD host registered and attempted initialization. The card did not respond to CMD8 or CMD55. Known-good media and read/write testing remain pending. |
| Location | GeoClue starts the BCM4773 GNSS receiver on demand and receives checksum-valid NMEA over a private Unix socket. The packaged GeoClue client also received a coarse network estimate. | Qualify outdoor satellite reports, a GNSS position fix and the effect of orbit assistance. |
| LTE | ModemManager is active and lists no modem. | Securely bring up the Exynos modem transport, then validate SIM registration and mobile data in NetworkManager. |
| Cameras, flash and iris sensor | The S5K3H1 front camera supplies V4L2 MMAP and blocking reads at 1632×922 BG10. Ubuntu GStreamer debayers and sends the live stream to the stock GNOME Wayland compositor through the Front Camera launcher. The S5K2L2 rear ROM is readable. The white torch uses the Linux LED class. | Confirm visible preview on the panel, generic camera app support, the active-image crop, rear imaging and autofocus, flash strobe, iris support and visible torch output. |
| NFC | The S3NRN82 binds to the Linux NFC class at boot. Generic netlink device-up completed CORE_RESET and CORE_INIT, discovery started and stopped, and power-down succeeded. The sequence passed with the shared LDO39 supply, including after s2idle and an ordinary reboot. It also passed while optical acquisition was active. | Identify and read a physical tag. |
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
