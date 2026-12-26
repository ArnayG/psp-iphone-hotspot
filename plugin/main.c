// Kernel plugin that lets a PSP-3000 join an iPhone hotspot in every game.
//
// It turns on the 802.11g join request in the Wi-Fi chip's firmware, in RAM,
// and then restarts the chip through the driver's own WLAN switch handler,
// because the chip has usually loaded the original by the time plugins start.
// See docs/INVESTIGATION.md.
#include <pspkernel.h>
#include <psploadcore.h>
#include <string.h>
#include "patch.h"
PSP_MODULE_INFO("HotspotFixPlugin",PSP_MODULE_KERNEL,1,0);
PSP_NO_CREATE_MAIN_THREAD();
#define LOG "ms0:/SEPLUGINS/hotspot_fix.txt"
typedef volatile unsigned int word;
static char *driver; // Null when the driver is not the one that was studied.

static word *at(char *base,int offset){return (word *)(base+offset);}
static int matches(char *base,int offset,const unsigned int *code,int n){
 for(int i=0;i<n;i++)if(at(base,offset)[i]!=code[i])return 0;
 return 1;
}
// Keep only the latest result, and write only when it changes.
static void status(const char *text){
 char old[96];int n=0,size=strlen(text);
 SceUID f=sceIoOpen(LOG,PSP_O_RDONLY,0);
 if(f>=0){n=sceIoRead(f,old,sizeof old);sceIoClose(f);}
 if(n==size&&!memcmp(old,text,size))return;
 f=sceIoOpen(LOG,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);
 if(f>=0){sceIoWrite(f,text,size);sceIoClose(f);}
}
static word *device(void){
 unsigned int lui=*at(driver,GET_STATE),lw=*at(driver,GET_STATE+4);
 return *(word **)((lui<<16)+(int)(short)lw);
}
static int powered(word *d){word *chip=(word *)d[CHIP];return chip&&(*chip&1);}
static int restart(SceSize n,void *p){
 (void)n;(void)p;
 void (*move)(int,void *)=(void *)(driver+SWITCH);
 int (*physical)(void)=(void *)(driver+GET_SWITCH);
 word *d=NULL;
 for(int i=0;i<50&&!(d=device());i++)sceKernelDelayThread(100000);
 if(!d)status("The Wi-Fi driver did not start.\n");
 else if(!d[SWITCH_ON])status("On. Wi-Fi uses the fix when the WLAN switch is turned on.\n");
 else if(d[ATTACHED])status("Ready, but Wi-Fi was in use. Turn the WLAN switch off and on.\n");
 else{
  // Off takes 1.6 s, then the driver's thread powers the chip down.
  int i;move(0,(void *)d);
  for(i=0;i<100&&powered(d);i++)sceKernelDelayThread(100000);
  int off=!powered(d);
  sceKernelDelayThread(300000);
  // The real switch may have moved meanwhile. If so, the driver handled it.
  if(!d[SWITCH_ON]&&physical()>0)move(1,(void *)d);
  status(off?"On. Wi-Fi was restarted with the fix.\n":"The Wi-Fi chip did not turn off. Turn the WLAN switch off and on.\n");
 }
 return sceKernelExitDeleteThread(0);
}
int module_start(SceSize n,void *p){
 (void)n;(void)p;
 // A negative result makes the custom firmware unload the plugin.
 SceModule *chip=sceKernelFindModuleByName("sceWlanFirmVoyager_driver"),*m=sceKernelFindModuleByName("sceWlan_Driver");
 if(!chip||!m)return -1; // No Wi-Fi here, as in PS1 games.
 char *b=(char *)chip->text_addr;
 if(*at(b,IMAGE)!=IMAGE_WORD||*at(b,IMAGE+4)!=IMAGE_ADDRESS||*at(b,CODE)!=CODE_OLD||*at(b,CRC)!=CRC_OLD){
  if(*at(b,CODE)!=CODE_NEW)status("Different Wi-Fi firmware. Nothing was changed.\n");
  return -1;
 }
 *at(b,CODE)=CODE_NEW;*at(b,CRC)=CRC_NEW;
 driver=(char *)m->text_addr;
 if(!matches(driver,SWITCH,switchCode,7)||!matches(driver,GET_STATE+8,stateCode,4)
  ||*at(driver,GET_STATE)>>16!=0x3c03||*at(driver,GET_STATE+4)>>16!=0x8c65){
  status("Ready, but this driver is unknown. Turn the WLAN switch off and on.\n");return 0;
 }
 SceUID t=sceKernelCreateThread("HotspotFix",restart,0x18,0x1000,0,NULL);
 if(t<0||sceKernelStartThread(t,0,NULL)<0)status("Ready. Turn the WLAN switch off and on.\n");
 return 0;
}
int module_stop(SceSize n,void *p){(void)n;(void)p;return 0;}
