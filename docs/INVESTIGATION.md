# How the cause was found

Hardware: one PSP-3000 on firmware 6.61 with ARK-5, and an iPhone 18 Pro.

## What was tried

| Idea | Result |
|---|---|
| Wrong security type (TKIP) | Ruled out. It failed the same way with AES |
| Wrong password | Ruled out. The failure comes before the password is used |
| Broken WPA2 support in ARK | Ruled out. A WPA2 AES home network connected |
| Faulty PSP Wi-Fi hardware | Ruled out by the same home network test |
| CPU speed | Ruled out. The iPhone failed at both 333 and 222 MHz |
| Wi-Fi channel | Ruled out. The hotspot was on channel 6, which the PSP allows |
| iPhone security settings | Ruled out. The capture showed plain WPA2 with AES |
| iPhone requires faster speeds | **Confirmed by the capture** |

Two early conclusions were wrong. At first the PSP seemed to fail on every
network, which pointed to the PSP. Testing home Wi-Fi again showed it worked.
80410D09 was also first read as proof that the network had refused the PSP, but
the PSP's own driver can return it for local failures too. Only the capture
settled it.

## Step 1: log each connection stage

A small app recorded each state change with its time. Every iPhone attempt
looked like this:

```
   12 ms: state 0 to 2, event 0, 00000000
 3018 ms: state 2 to 0, event 6, 80410D09
```

State 2 is "joining". It never reached the key exchange, so the password was
never tested. Home Wi-Fi, saved with the same security type, connected.

## Step 2: record the connection over the air

A Mac can do this without extra software:

1. Hold Option, click the Wi-Fi icon and choose **Open Wireless Diagnostics**.
2. Choose **Window > Scan** and note the hotspot's channel.
3. Choose **Window > Sniffer**, pick that channel and 20 MHz, and click **Start**.
4. Try to connect on the PSP, then click **Stop**. The Mac is offline meanwhile.
5. The recording is saved in `/var/tmp`.

[`tools/join_report.py`](../tools/join_report.py) prints only the join messages,
without names or addresses:

```
python3 tools/join_report.py "/var/tmp/your-recording.pcap"
```

The important part of the result:

```
beacon     AP     required 1 2 5.5 11 6 12 24
auth       device -> AP      status 0
auth       AP -> device      status 0
assocReq   device -> AP      rates 1 2 5.5 11
assocResp  AP -> device      status 18
```

Status 18 means the device does not support all the rates the network requires.
It happened on both recorded attempts. The requested security matched the
hotspot's: WPA2, AES, pre-shared key.

## Step 3: find where the PSP lists its speeds

The PSP's `wlan.prx` driver sends the chip a join command with no speed list in
it, so the list had to come from the chip's own firmware.

That firmware is inside `sceWlanFirmVoyager_driver`. In the 6.61 update it is
encrypted and gzip-compressed. Unpacked, it holds a series of blocks:

```
command (4) | chip address (4) | length (4) | header CRC (4) | data | data CRC (4)
```

The chip runs ARM Thumb code. Its association request, at chip address `0x5D98`,
works like this:

```
add element 1:   1, 2, 5.5, 11
if (flag at 0xC001530D == 1)
    add element 50:  6, 9, 12, 18, 24, 36, 48, 54
```

So 802.11g joining was already there. The flag is copied from `0xC000910C`, which
the firmware sets to 0 while starting up. The list of eight extra speeds is
filled in whether or not it is used.

## Step 4: turn it on

The code that copies the flag is at `0xC00015EE`:

```
before   7800   ldrb r0, [r0]    ; read the setting, which is 0
after    2001   movs r0, #1      ; always 1
```

Each block has a checksum. CRC-32 (polynomial `0x04C11DB7`, initial value 0, no
reflection, no final XOR, big-endian) matched all 181 header checksums and all
181 data checksums in the original. After the change and one new data checksum,
all of them were checked again and passed.

The driver copies the firmware from RAM to the chip each time Wi-Fi powers up, so
changing that RAM and then switching WLAN off and on is enough. ARK's `kubridge`
functions allow this from a normal app.

## Step 5: make it automatic

Starting a game reloads the kernel modules, which undoes the change. ARK starts
plugins late in that process, after the Wi-Fi driver. The driver has its own thread
that powers the chip at startup, so by then the original firmware is usually loaded.

The driver registers one handler for the WLAN switch, at `0x29DC` in
`sceWlan_Driver`. "Off" sets a 1.6 second timer and then powers the chip down. "On"
powers it up and sends the firmware again. The plugin calls that handler with "off",
waits for the chip to lose power, then calls it with "on". It does nothing more if
the real switch is off or Wi-Fi is already connected.

This passed in an emulator with Sony's driver code. On a PSP-3000 it then reported that Wi-Fi was restarted with the fix, and another app joined the hotspot.

## Result

With the patch on, the PSP-3000 connected to the iPhone hotspot.

## Still unknown

- **Which speeds are really used.** There is no capture of a successful
  connection yet. The PSP may be receiving at 802.11g speeds, or the iPhone may be
  falling back to slower ones.
- **Speed, range, stability and battery life** have not been measured.
- **Other models.** The PSP-1000, PSP-2000, PSP Go and PSP Street have not been
  tested.
- **Other iPhones and Android phones** have not been tested. Any network that
  requires 802.11g rates should fail in the same way.
