// Offsets and words shared by the plugin, the app and the tests. They come
// from firmware 6.61. Everything is checked before anything is changed.
#ifndef PATCH_H
#define PATCH_H
// Module sceWlanFirmVoyager_driver: the Wi-Fi chip's own firmware.
enum {IMAGE=0x9b8,CODE=0x2090,CRC=0x2274};
#define IMAGE_WORD 0x00000001u
#define IMAGE_ADDRESS 0xC0000000u
#define CODE_OLD 0x780049E5u // ldrb r0,[r0]: load the 802.11g flag
#define CODE_NEW 0x200149E5u // movs r0,#1:   802.11g on
#define CRC_OLD 0x77CDBB11u
#define CRC_NEW 0xA627FFF2u
// Module sceWlan_Driver: Sony's driver on the main processor.
enum {
 SWITCH=0x29dc,     // void (int on, device): what the driver runs when the WLAN switch moves.
 GET_STATE=0x3c58,  // sceWlanGetSwitchState, which loads the device pointer.
 GET_SWITCH=0x18360 // The driver's import of sceSysconGetWlanSwitch.
};
// Fields of the device structure, as word numbers.
enum {CHIP=388/4,ATTACHED=392/4,SWITCH_ON=464/4};
static const unsigned int switchCode[7]={0x27bdfff0,0xafb00000,0x00a08021,0xafbf0008,0xafb10004,0x8ca50000,0x30a32000};
static const unsigned int stateCode[4]={0x8ca401d0,0x38830001,0x03e00008,0x2c620001};
#endif
