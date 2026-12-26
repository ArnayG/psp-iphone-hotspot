// Adds the hotspot plugin to ARK's plugin list, or removes it. The previous
// list is kept beside it as PLUGINS.BAK.
#ifndef INSTALL_H
#define INSTALL_H
#include "hotspot_fix.h" // The built plugin, as bytes.
#define PLUGIN "ms0:/SEPLUGINS/hotspot_fix.prx"
#define PLUGIN_LINE "always, " PLUGIN ", on"
static char listText[32768];static int listSize;
static int readFile(const char *path,char *to,int max){
 SceUID f=sceIoOpen(path,PSP_O_RDONLY,0);if(f<0)return -1;
 int n=sceIoLseek32(f,0,PSP_SEEK_END);sceIoLseek32(f,0,PSP_SEEK_SET);
 if(n>max||sceIoRead(f,to,n)!=n)n=-2;
 sceIoClose(f);return n;
}
// Write, then compare what the card holds with what was meant.
static int writeFile(const char *path,const void *from,int n){
 SceUID f=sceIoOpen(path,PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);if(f<0)return 0;
 int ok=sceIoWrite(f,from,n)==n;sceIoClose(f);sceIoSync("ms0:",0);
 static char check[4096];int at=0,got;
 f=sceIoOpen(path,PSP_O_RDONLY,0);if(f<0)return 0;
 while(ok&&(got=sceIoRead(f,check,sizeof check))>0){ok=at+got<=n&&!memcmp(check,(const char *)from+at,got);at+=got;}
 sceIoClose(f);return ok&&at==n;
}
// ARK reads its own list and the one in SEPLUGINS. Use the first that exists.
static const char *findList(char *backup){
 static const char *const folders[]={"ms0:/PSP/SAVEDATA/ARK_01234/","ms0:/SEPLUGINS/"};static char path[64];
 for(int i=0;i<2;i++){
  sprintf(path,"%sPLUGINS.TXT",folders[i]);sprintf(backup,"%sPLUGINS.BAK",folders[i]);
  listSize=readFile(path,listText,sizeof listText-128);
  if(listSize>=0){listText[listSize]=0;return path;}
  if(listSize==-2)return NULL; // There, but unreadable. Leave it alone.
 }
 listSize=0;listText[0]=0;return path;
}
static int pluginInstalled(void){
 char backup[64];SceIoStat s;
 return findList(backup)&&strstr(listText,PLUGIN_LINE)&&sceIoGetstat(PLUGIN,&s)>=0;
}
static void dropLines(void){
 char *from=listText,*to=listText;
 while(*from){
  char *end=strchr(from,'\n');int n=end?end-from+1:(int)strlen(from);
  char *hit=strstr(from,"hotspot_fix.prx");
  if(!hit||hit>=from+n){memmove(to,from,n);to+=n;}
  from+=n;
 }
 *to=0;listSize=to-listText;
}
static int setPlugin(int on){
 char backup[64];const char *path=findList(backup);
 if(!path||(listSize&&!writeFile(backup,listText,listSize)))return 0;
 sceIoMkdir("ms0:/SEPLUGINS",0777);
 if(on&&!writeFile(PLUGIN,hotspot_fix,size_hotspot_fix))return 0;
 dropLines();
 if(on){
  if(listSize&&listText[listSize-1]!='\n')listText[listSize++]='\n';
  strcpy(listText+listSize,PLUGIN_LINE "\n");listSize+=strlen(PLUGIN_LINE)+1;
 }
 return writeFile(path,listText,listSize);
}
#endif
