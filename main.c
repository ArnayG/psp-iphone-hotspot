// Lets a PSP-3000 join an iPhone hotspot, and logs why a connection fails.
// The log never contains network names, addresses or keys.
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspnet.h>
#include <pspnet_inet.h>
#include <pspnet_apctl.h>
#include <pspwlan.h>
#include <kubridge.h>
#include <psploadcore.h>
#include <psputility_netmodules.h>
#include <psputility_netparam.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
PSP_MODULE_INFO("HotspotFix", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);
#define print pspDebugScreenPrintf
static const char *const types[]={"None","WEP","WPA (type 2)","WPA-PSK (TKIP)","WPA-PSK (AES)"};
static const char *typeName(int t){return t>=0&&t<5?types[t]:"Unknown";}
static volatile int quit,lastError,reached;
// Each change of state with its time, to separate an instant local failure
// from a wait for the network.
static volatile struct {int from,to,what,error;uint ms;} steps[24];
static volatile int stepCount;static uint began;
static uint now(void){return sceKernelGetSystemTimeLow()/1000;}
static int leave(int a,int b,void *c){(void)a;(void)b;(void)c;quit=1;return 0;}
static int callbacks(SceSize n,void *p){
 (void)n;(void)p;
 sceKernelRegisterExitCallback(sceKernelCreateCallback("Exit",leave,NULL));
 sceKernelSleepThreadCB();return 0;
}
// Show a line and flush it to the card, so a hang still leaves a record.
static void note(const char *format,...){
 char line[160];va_list list;va_start(list,format);vsnprintf(line,sizeof line,format,list);va_end(list);
 print(" %s\n",line);
 SceUID f=sceIoOpen("hotspot-fix.txt",PSP_O_WRONLY|PSP_O_CREAT|PSP_O_APPEND,0777);
 if(f>=0){sceIoWrite(f,line,strlen(line));sceIoWrite(f,"\n",1);sceIoClose(f);sceIoSync("ms0:",0);}
}
static const char *meaning(unsigned e){
 switch(e){
  case 0x80410d09:return "joining failed, before the password was used";
  case 0x80410d07:case 0x80410d11:return "the network did not answer";
  case 0x80411082:return "key exchange timed out, so check the password";
  case 0x80410a06:return "the WLAN switch is off";
  case 0x80410a07:return "the connection was lost";
 }
 return "other error";
}
// Sony's firmware for the PSP-3000 Wi-Fi chip has a complete 802.11g join
// request, but clears the flag that enables it. An iPhone hotspot requires 6,
// 12 and 24 Mbps, so it rejects the plain 802.11b request with status 18. This
// changes "load the flag" to "flag = 1" and corrects that block's CRC. The
// driver copies the firmware from this memory whenever Wi-Fi powers up.
// Nothing in flash is touched, and a restart of the PSP undoes it.
// Returns 2 when the plugin has already done this and restarted Wi-Fi.
#include "plugin/patch.h"
#include "install.h"
static int enableG(void){
 SceModule m;memset(&m,0,sizeof m);
 int found=kuKernelFindModuleByName("sceWlanFirmVoyager_driver",&m);
 if(found<0||!m.text_addr){note("802.11g patch: chip firmware not found, %08X",found);return 0;}
 char *base=(char *)m.text_addr;
 uint start=kuKernelPeekw(base+IMAGE),address=kuKernelPeekw(base+IMAGE+4);
 uint code=kuKernelPeekw(base+CODE),crc=kuKernelPeekw(base+CRC);
 if(start==1&&address==0xC0000000&&code==0x200149E5&&crc==0xA627FFF2){note("802.11g patch: already on");return 2;}
 if(start!=1||address!=0xC0000000||code!=0x780049E5||crc!=0x77CDBB11){
  note("802.11g patch: different firmware, not changed. %08X %08X %08X %08X",start,address,code,crc);return 0;
 }
 kuKernelPokew(base+CODE,0x200149E5);kuKernelPokew(base+CRC,0xA627FFF2);
 kuKernelIcacheInvalidateAll();
 int ok=kuKernelPeekw(base+CODE)==0x200149E5&&kuKernelPeekw(base+CRC)==0xA627FFF2;
 note("802.11g patch: %s",ok?"on":"could not write");return ok;
}
// Wi-Fi only reads the changed firmware when it powers up.
static void restartWifi(void){
 pspDebugScreenClear();
 print("\n PSP IPHONE HOTSPOT FIX\n\n The iPhone hotspot fix is ready.\n\n Slide the WLAN switch OFF.\n");
 while(!quit&&sceWlanGetSwitchState())sceKernelDelayThread(50000);
 print("\n Good. Now slide it back ON.\n");
 sceKernelDelayThread(1000000);
 while(!quit&&!sceWlanGetSwitchState())sceKernelDelayThread(50000);
 sceKernelDelayThread(1500000);
}
// With the plugin, Wi-Fi restarts by itself just after an app opens.
static void waitForWifi(void){
 pspDebugScreenClear();print("\n Getting Wi-Fi ready...\n");
 for(int i=0;i<80&&!quit&&!(sceWlanGetSwitchState()&&sceWlanDevIsPowerOn());i++)sceKernelDelayThread(100000);
 sceKernelDelayThread(1500000);
}
static void event(int from,int to,int what,int error,void *arg){
 (void)arg;
 int i=stepCount;
 if(i<24){steps[i].from=from;steps[i].to=to;steps[i].what=what;steps[i].error=error;steps[i].ms=now()-began;stepCount=i+1;}
 if(to>reached)reached=to;
 if(error)lastError=error;
}
static uint pressed(void){
 static uint before=~0u;SceCtrlData pad;sceCtrlReadBufferPositive(&pad,1);
 uint hit=pad.Buttons&~before;before=pad.Buttons;return hit;
}
static int number(int slot,int id){netData d;memset(&d,0,sizeof d);return sceUtilityGetNetParam(slot,id,&d)<0?-1:(int)d.asUint;}
// Returns 1 once the network accepts the PSP and gives it an address.
static int attempt(const char *label,int slot,int mhz){
 scePowerSetClockFrequency(mhz,mhz,mhz/2);
 lastError=reached=stepCount=0;began=now();
 int channel=-1,strength=-1,security=-1;
 int result=sceNetApctlConnect(slot),state=0,joined=0,keys=0,moved=0;
 if(result<0){note("%s: could not start, %08X",label,result);return 0;}
 for(int i=0;i<2250&&!quit;i++){
  sceKernelDelayThread(20000);
  if(sceNetApctlGetState(&state)<0)break;
  if(state)moved=1;
  if(state>=PSP_NET_APCTL_STATE_JOINING){
   SceNetApctlInfo info;
   if(sceNetApctlGetInfo(PSP_NET_APCTL_INFO_CHANNEL,&info)>=0)channel=info.channel;
   if(sceNetApctlGetInfo(PSP_NET_APCTL_INFO_STRENGTH,&info)>=0)strength=info.strength;
   if(sceNetApctlGetInfo(PSP_NET_APCTL_INFO_SECURITY_TYPE,&info)>=0)security=info.securityType;
  }
  if(state==PSP_NET_APCTL_STATE_JOINING)joined=1;
  if(state==PSP_NET_APCTL_STATE_KEY_EXCHANGE)keys=1;
  if(state==PSP_NET_APCTL_STATE_GOT_IP){note("%s: CONNECTED in %u ms, channel %d, signal %d%%",label,now()-began,channel,strength);return 1;}
  if(!state&&(moved||lastError||i>250))break;
 }
 note("%s: failed, %08X, %s",label,lastError,meaning(lastError));
 note("  %d MHz, last state %d, joining %d, key exchange %d",mhz,state,joined,keys);
 note("  channel %d, signal %d%%, security %d",channel,strength,security);
 for(int i=0;i<stepCount;i++)note("  %5u ms: state %d to %d, event %d, %08X",steps[i].ms,steps[i].from,steps[i].to,steps[i].what,steps[i].error);
 sceNetApctlDisconnect();
 for(int i=0;i<50&&sceNetApctlGetState(&state)>=0&&state;i++)sceKernelDelayThread(100000);
 return 0;
}
static void check(int slot,const char *name){
 int type=number(slot,PSP_NETPARAM_SECURE);
 pspDebugScreenClear();
 print("\n %s\n\n",name);
 note("--- Connection %d, saved as %s (%d)",slot,typeName(type),type);
 print(" Each try can take up to 45 seconds.\n\n");
 int ok=attempt("333 MHz",slot,333);
 if(!ok&&!quit)ok=attempt("222 MHz",slot,222);
 if(!ok&&!quit)ok=attempt("Third try",slot,333);
 print(ok?"\n It works.\n":"\n Still failing. See hotspot-fix.txt next to this app.\n");
 print("\n O: disconnect and go back   HOME: quit\n");
 while(!quit&&!(pressed()&PSP_CTRL_CIRCLE))sceKernelDelayThread(16000);
 if(ok)sceNetApctlDisconnect();
}
int main(void){
 int t=sceKernelCreateThread("callbacks",callbacks,0x11,0x1000,PSP_THREAD_ATTR_USER,NULL);
 if(t>=0)sceKernelStartThread(t,0,NULL);
 pspDebugScreenInit();
 sceCtrlSetSamplingMode(PSP_CTRL_MODE_DIGITAL);
 note("Hotspot Fix 2, firmware %08X",sceKernelDevkitVersion());
 int patched=enableG();
 if(patched==2)waitForWifi();else if(patched)restartWifi();
 int installed=pluginInstalled();
 int a=sceUtilityLoadNetModule(PSP_NET_MODULE_COMMON),b=sceUtilityLoadNetModule(PSP_NET_MODULE_INET);
 int c=sceNetInit(128*1024,42,4*1024,42,4*1024),d=sceNetInetInit(),e=sceNetApctlInit(0x8000,48);
 if(a<0||b<0||c<0||d<0||e<0)note("Network start: %08X %08X %08X %08X %08X",a,b,c,d,e);
 int handler=sceNetApctlAddHandler(event,NULL);
 int slots[20],n=0,sel=0,draw=1;static char names[20][128];
 for(int i=1;i<100&&n<20;i++)if(sceUtilityCheckNetParam(i)==0){
  netData value;memset(&value,0,sizeof value);
  if(sceUtilityGetNetParam(i,PSP_NETPARAM_NAME,&value)<0)continue;
  value.asString[127]=0;strcpy(names[n],value.asString);slots[n++]=i;
 }
 note("connections %d, 802.11g %d",n,patched);
 while(!quit){
  if(draw){
   draw=0;pspDebugScreenClear();
   print("\n PSP IPHONE HOTSPOT FIX\n\n iPhone hotspot fix: %s\n\n Turn on the WLAN switch. For a hotspot, keep the iPhone's\n Personal Hotspot screen open.\n\n",patched?"ON":"NOT AVAILABLE");
   if(!n)print(" No saved connections. Make one in Network Settings first.\n");
   for(int i=0;i<n;i++)print(" %c %s   %s\n",i==sel?'>':' ',names[i],typeName(number(slots[i],PSP_NETPARAM_SECURE)));
   print("\n Up/Down: choose   X: test   HOME: quit\n\n Automatic fix in every game: %s\n Square: %s\n",installed?"INSTALLED":"not installed",installed?"remove it":"install it");
  }
  uint hit=pressed();
  if(n&&hit&PSP_CTRL_UP){sel=(sel+n-1)%n;draw=1;}
  if(n&&hit&PSP_CTRL_DOWN){sel=(sel+1)%n;draw=1;}
  if(hit&PSP_CTRL_SQUARE&&(patched||installed)){
   int ok=setPlugin(!installed);installed=pluginInstalled();draw=1;
   note("Automatic fix: %s",!ok?"could not change it. Your plugin list has a copy, PLUGINS.BAK":installed?"installed. It starts with the next game or app":"removed");
   sceKernelDelayThread(2500000);
  }
  if(n&&hit&PSP_CTRL_CROSS){
   if(!sceWlanGetSwitchState())print("\n The WLAN switch is off.\n");
   else{check(slots[sel],names[sel]);draw=1;}
  }
  sceKernelDelayThread(16000);
 }
 if(handler>=0)sceNetApctlDelHandler(handler);
 sceNetApctlTerm();sceNetInetTerm();sceNetTerm();
 sceUtilityUnloadNetModule(PSP_NET_MODULE_INET);sceUtilityUnloadNetModule(PSP_NET_MODULE_COMMON);
 sceKernelExitGame();return 0;
}
