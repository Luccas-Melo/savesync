/* Local API boundary: current Windows user and SYSTEM only. */
#pragma once
#include <windows.h>
#include <sddl.h>
#include <string.h>
#pragma comment(lib,"advapi32.lib")
static int ss_private_security(SECURITY_ATTRIBUTES* sa,PSECURITY_DESCRIPTOR* descriptor){
 HANDLE token=NULL;DWORD bytes=0;TOKEN_USER* user=NULL;LPWSTR sid=NULL;wchar_t sddl[256];int ok=0;
 *descriptor=NULL;memset(sa,0,sizeof(*sa));
 if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return 0;
 GetTokenInformation(token,TokenUser,NULL,0,&bytes);user=(TOKEN_USER*)LocalAlloc(LPTR,bytes);
 if(user&&GetTokenInformation(token,TokenUser,user,bytes,&bytes)&&ConvertSidToStringSidW(user->User.Sid,&sid)){
  if(_snwprintf_s(sddl,_countof(sddl),_TRUNCATE,L"D:P(A;;GA;;;SY)(A;;GA;;;%ls)",sid)>0&&ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl,SDDL_REVISION_1,descriptor,NULL)){
   sa->nLength=sizeof(*sa);sa->lpSecurityDescriptor=*descriptor;ok=1;
  }
 }
 if(sid)LocalFree(sid);if(user)LocalFree(user);CloseHandle(token);return ok;
}
static int ss_token_valid(const char* text){size_t i;if(!text||strlen(text)!=32)return 0;for(i=0;i<32;i++)if(!((text[i]>='0'&&text[i]<='9')||(text[i]>='a'&&text[i]<='f')))return 0;return 1;}
static int ss_token_equal(const char* a,const char* b){volatile unsigned difference=0;size_t i;if(!ss_token_valid(a)||!ss_token_valid(b))return 0;for(i=0;i<32;i++)difference|=(unsigned char)a[i]^(unsigned char)b[i];return difference==0;}

static int ss_random_token(char* out,int cb){unsigned char raw[16];HCRYPTPROV provider=0;static const char hex[]="0123456789abcdef";int i,ok=0;if(cb<=0)return 0;out[0]=0;if(cb<33)return 0;if(CryptAcquireContextW(&provider,NULL,NULL,PROV_RSA_FULL,CRYPT_VERIFYCONTEXT)){ok=CryptGenRandom(provider,sizeof(raw),raw)!=0;CryptReleaseContext(provider,0);}if(!ok)return 0;for(i=0;i<16;i++){out[i*2]=hex[raw[i]>>4];out[i*2+1]=hex[raw[i]&15];}out[32]=0;SecureZeroMemory(raw,sizeof(raw));return 1;}
