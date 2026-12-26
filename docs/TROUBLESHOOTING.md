# Symptoms and fixes

## Does this match your problem?

This fix is for a PSP-3000 with all of these symptoms:

- Joining the iPhone hotspot fails with **80410D09**: "A connection to the access
  point could not be established. Check the security settings for the network and
  try again."
- The PSP finds the hotspot when it scans.
- It fails about 3 seconds after you start connecting, every time.
- It still fails with the right password and **WPA-PSK (AES)**.
- The same PSP can join another WPA2 network, such as home Wi-Fi.

The last one matters most. If the PSP can't join any WPA2 network, start with
your custom firmware and security type.

## What each symptom means

| Symptom | Likely cause | What to do |
|---|---|---|
| 80410D09 on the iPhone only | The iPhone requires 802.11g speeds | Use this fix |
| 80410D09 on every WPA2 network | Wrong security type, or no WPA2 support | Choose WPA-PSK (AES) and start your custom firmware first |
| The hotspot isn't found | It is on 5 GHz, which the PSP can't use, or it is hidden | Turn on Maximize Compatibility and stay on the Personal Hotspot screen |
| 80410D07 or 80410D11 | The network did not answer | Move closer and try again |
| 80411082 | The key exchange timed out | Check the password |
| 80410A06 | The WLAN switch is off | Turn it on |
| 80410A07 | The connection was lost | Move closer and reconnect |

The app logs these codes in `hotspot-fix.txt`. The meanings come from studying
firmware 6.61, not from Sony documentation.

## Problems with this app

**"802.11g patch: chip firmware not found"**
Your PSP isn't using the `sceWlanFirmVoyager_driver` firmware. Other PSP models
may use a different chip. Nothing was changed.

**"802.11g patch: different firmware, not changed"**
The module was found, but its contents don't match 6.61. Please open an issue
with your PSP model, firmware version and the numbers from that line.

**"iPhone hotspot fix: ON", but it still fails**
Turn the WLAN switch off and on again. The chip only loads the changed firmware
when it powers up.

**It connects here, but not in a game**
Starting a game reloads the original firmware. The [plugin](../README.md#the-plugin)
applies the fix again at each launch. If it is installed, read
`ms0:/SEPLUGINS/hotspot_fix.txt`.

**It worked yesterday, but not today**
The fix doesn't survive a restart. Run your custom firmware if it is temporary,
then this app, and use the WLAN switch when asked.

**Wi-Fi stopped working completely**
Fully shut down the PSP and start it again. That restores the original firmware.

## Reporting results

Please include the PSP model, firmware, custom firmware, iPhone model, iOS
version and `hotspot-fix.txt`. The log has no network names, addresses or
passwords. **Don't upload a raw Wi-Fi capture**: it contains network names and
device addresses, including your neighbours'.
