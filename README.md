# PSP iPhone hotspot fix

Lets a PSP-3000 join an iPhone Personal Hotspot that fails with:

> A connection error has occurred. A connection to the access point could not be
> established. Check the security settings for the network and try again.
> (80410D09)

The message blames the security settings. In the case studied here, the password
and security type were fine: the iPhone rejected the PSP because of its Wi-Fi
speeds.

**The short version:** the iPhone requires 802.11g speeds, and the PSP only offers
802.11b. The PSP's Wi-Fi chip can offer both, but Sony left that turned off. This
app turns it on until the PSP restarts.

- [Symptoms and fixes](docs/TROUBLESHOOTING.md): check that this is your problem,
  and what to do if it doesn't work
- [How the cause was found](docs/INVESTIGATION.md): what was ruled out, the Wi-Fi
  capture and the firmware analysis

## Status

| | |
|---|---|
| Tested | One PSP-3000, firmware 6.61, ARK-5, with an iPhone 18 Pro |
| Not tested | Other PSP models, other iPhones, other custom firmware |
| Lasts | The app: until you start or quit a game. The plugin: applied again at every launch |

There are two parts:

- **The app** connects and shows what went wrong. The fix is confirmed on hardware.
- **The plugin** applies the fix automatically in every game. It is new and **has not
  run on a real PSP yet**. Its compiled code passes a test in a MIPS emulator against
  Sony's 6.61 driver and chip firmware.

The v0.1 download has only the app. To try the plugin, build from source.

## Use it

You need custom firmware with WPA2 support, such as ARK.

1. Download the ZIP from [Releases](../../releases) and copy its `PSP` folder to
   the root of the memory stick.
2. On the iPhone, open **Settings > Personal Hotspot**. Turn on **Allow Others to
   Join** and **Maximize Compatibility**, and stay on that screen.
3. If you haven't yet, add the hotspot in the PSP's Network Settings with
   **WPA-PSK (AES)**.
4. Open **iPhone Hotspot Fix** on the PSP. When asked, slide the WLAN switch
   off, then on.
5. Check that it says **iPhone hotspot fix: ON**, choose the hotspot, and press X.

6. In a build from source, press **Square** to install the plugin. It starts with the
   next game or app, and you no longer need the WLAN switch. Press Square again to
   remove it.

Results are saved in `hotspot-fix.txt` next to the app. It contains no network
names, addresses or passwords.

## The cause

A Wi-Fi capture showed the whole exchange. The PSP finds the hotspot and
authenticates, then is refused when it tries to associate:

```
PSP    -> iPhone  association request   rates 1 2 5.5 11
iPhone -> PSP     association response  status 18
```

Status 18 means the device does not support all the rates the network requires.
The hotspot marked these as required: **1, 2, 5.5, 11, 6, 12 and 24 Mbps**. The
last three are 802.11g rates, and the PSP asks to join as an 802.11b device. A
WPA2 AES home network worked with the same PSP.

The PSP-3000's Wi-Fi chip firmware (`sceWlanFirmVoyager_driver`) already contains
an 802.11g association request. One flag decides whether to add the extended
rates (6 to 54 Mbps), and the firmware sets that flag to 0 at startup.

## The patch

It changes one instruction, so the flag is always read as 1, then corrects the
checksum of that firmware block. Offsets are from the module's `text_addr`:

| Offset | Original | Patched | Meaning |
|---|---|---|---|
| `0x2090` | `0x780049E5` | `0x200149E5` | `ldrb r0, [r0]` becomes `movs r0, #1` |
| `0x2274` | `0x77CDBB11` | `0xA627FFF2` | Block checksum |

- The instruction is at `0xC00015EE` in the chip's own memory (ARM Thumb code).
- The checksum is CRC-32 with polynomial `0x04C11DB7`, initial value 0, no
  reflection and no final XOR, stored big-endian.
- The driver copies the firmware from RAM to the chip when Wi-Fi powers up. That
  is why the WLAN switch has to be turned off and on.

The app checks the original values first and changes nothing if they differ. It
writes only to RAM, never to flash, so a full restart undoes it.

The `03g`, `04g`, `07g` and `09g` firmware files in the 6.61 update contain
identical chip firmware. The `01g` and `02g` files were not examined.

## The plugin

[`plugin/`](plugin) is a kernel plugin for ARK. The app installs it for you. To do it
by hand, put `hotspot_fix.prx` in `ms0:/SEPLUGINS/` and add this to `PLUGINS.TXT`:

```
always, ms0:/SEPLUGINS/hotspot_fix.prx, on
```

At each launch it checks the firmware, makes the two changes, then restarts the
Wi-Fi chip. The restart takes about 3 seconds, because the chip has usually loaded
the original firmware before plugins start. It calls the driver's own WLAN switch
handler, so this is the same as moving the switch by hand.

Its last result is in `ms0:/SEPLUGINS/hotspot_fix.txt`. If something won't start,
hold **START** while it launches and ARK skips all plugins.

Want your PSP to use the iPhone's GPS too? See
[psp-iphone-gps](https://github.com/ArnayG/psp-iphone-gps).

## Build

With [PSPDEV](https://pspdev.github.io/) installed, this builds the plugin and the
app that contains it:

```
make
```

## Safety

This changes how the PSP's radio firmware behaves, and it comes with no warranty.
If Wi-Fi stops working, fully shut down the PSP and start it again.

## Credits

[ARK](https://github.com/PSP-Arkfive/ARK-5) provides WPA2 support and the memory
functions used here, and [PSPDEV](https://github.com/pspdev) provides the SDK. No
Sony code or firmware is included. This project is not affiliated with Sony or
Apple.
