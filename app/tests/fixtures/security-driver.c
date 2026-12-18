#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <aclapi.h>
static int fail_rng;
static BOOL WINAPI test_random(HCRYPTPROV provider,DWORD size,BYTE* bytes){if(fail_rng)return FALSE;return CryptGenRandom(provider,size,bytes);}
#define CryptGenRandom test_random
#include "local_security.h"
#undef CryptGenRandom
#include "api_request.h"
#include "zip.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"failed: %s\n",#x);return 2;}}while(0)
void v2_free(V2Manifest* m){free(m->files);memset(m,0,sizeof(*m));}
static int acl_valid(PSECURITY_DESCRIPTOR descriptor){BOOL present,def;PACL acl;unsigned i;HANDLE token;DWORD n=0;TOKEN_USER* user;int mine=0,system=0;SID_IDENTIFIER_AUTHORITY nt=SECURITY_NT_AUTHORITY;PSID sy=NULL;CHECK(GetSecurityDescriptorDacl(descriptor,&present,&acl,&def)&&present&&acl&&acl->AceCount==2);CHECK(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token));GetTokenInformation(token,TokenUser,NULL,0,&n);user=(TOKEN_USER*)calloc(n,1);CHECK(user&&GetTokenInformation(token,TokenUser,user,n,&n));CHECK(AllocateAndInitializeSid(&nt,1,SECURITY_LOCAL_SYSTEM_RID,0,0,0,0,0,0,0,&sy));for(i=0;i<acl->AceCount;i++){ACCESS_ALLOWED_ACE* ace;CHECK(GetAce(acl,i,(void**)&ace));CHECK(ace->Header.AceType==ACCESS_ALLOWED_ACE_TYPE);if(EqualSid(&ace->SidStart,user->User.Sid))mine++;else if(EqualSid(&ace->SidStart,sy))system++;else CHECK(0);}CHECK(mine==1&&system==1);FreeSid(sy);free(user);CloseHandle(token);return 0;}
int wmain(int argc,wchar_t** argv){
 if(argc==2&&!wcscmp(argv[1],L"security")){char a[40],b[40];SECURITY_ATTRIBUTES sa;PSECURITY_DESCRIPTOR sd=NULL;CHECK(ss_random_token(a,sizeof(a))&&ss_token_valid(a));CHECK(ss_random_token(b,sizeof(b))&&strcmp(a,b));CHECK(ss_token_equal(a,a)&&!ss_token_equal(a,b)&&!ss_token_equal("","")&&!ss_token_equal(NULL,a));fail_rng=1;strcpy_s(b,sizeof(b),a);CHECK(!ss_random_token(b,sizeof(b))&&!b[0]);CHECK(!ss_random_token(b,2)&&!b[0]);CHECK(ss_private_security(&sa,&sd)&&!sa.bInheritHandle);CHECK(acl_valid(sd)==0);LocalFree(sd);puts("secure random failure, strict tokens and private ACL: PASS");return 0;}
 if(argc==2&&!wcscmp(argv[1],L"pipe")){HANDLE h=CreateFileW(L"\\\\.\\pipe\\savesync",READ_CONTROL,0,NULL,OPEN_EXISTING,0,NULL);PSECURITY_DESCRIPTOR sd=NULL;CHECK(h!=INVALID_HANDLE_VALUE);CHECK(GetSecurityInfo(h,SE_KERNEL_OBJECT,DACL_SECURITY_INFORMATION,NULL,NULL,NULL,NULL,&sd)==ERROR_SUCCESS);CHECK(acl_valid(sd)==0);LocalFree(sd);CloseHandle(h);return 0;}
 if(argc==3&&!wcscmp(argv[1],L"manifest")){V2Manifest m;int ok=zip_manifest(argv[2],&m);if(ok)v2_free(&m);printf("%d\n",ok);return 0;}
 if(argc==4&&!wcscmp(argv[1],L"replace")){printf("%d\n",zip_replace_dir(argv[2],argv[3],NULL));return 0;}
 if(argc==4&&!wcscmp(argv[1],L"extract")){printf("%d\n",zip_extract(argv[2],argv[3],NULL));return 0;}
 return 3;
}
