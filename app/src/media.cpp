#include "media.h"
#include "game_catalog.h"
#include "preferences.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <utility>
#include <gdiplus.h>
#include <mmsystem.h>
#include <wincrypt.h>
#include <string>
#include <vector>
#include <cstdio>
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"winmm.lib")
#pragma comment(lib,"crypt32.lib")
namespace {
bool location(const Game* game,wchar_t* out){out[0]=0;for(const char* at=game->id;*at;at++)if(!((*at>='a'&&*at<='z')||(*at>='A'&&*at<='Z')||(*at>='0'&&*at<='9')||*at=='-'||*at=='_'))return false;if(!game->id[0])return false;wchar_t root[1024],folder[1024],name[128];ss_data_dir(root,1024);ss_path_join(root,L"executables",folder,1024);ss_ensure_dir(folder);_snwprintf_s(name,128,_TRUNCATE,L"%hs.path",game->id);ss_path_join(folder,name,out,1024);return out[0]!=0;}
bool regular(const wchar_t* path){DWORD a=GetFileAttributesW(path);return a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT));}

std::wstring in_root(const std::wstring& root,const std::wstring& exe){for(const wchar_t* sub:{L"",L"bin\\"}){auto file=root+L"\\"+sub+exe;if(regular(file.c_str()))return file;}
 auto config=root+L"\\current.json";FILE* input=_wfopen(config.c_str(),L"rb");if(input){char raw[2049]={0};size_t n=fread(raw,1,2048,input);fclose(input);std::string text(raw,n);auto at=text.find("\"version\"");if(at!=std::string::npos){at=text.find(':',at);if(at!=std::string::npos){at=text.find('"',at);auto end=at==std::string::npos?at:text.find('"',at+1);if(end!=std::string::npos){auto version=text.substr(at+1,end-at-1);if(!version.empty()&&version.size()<64&&version.find("..")==std::string::npos&&version.find_first_of("/\\:\"")==std::string::npos){wchar_t wide[64];u8_to_w(version.c_str(),wide,64);auto file=root+L"\\versions\\"+wide+L"\\"+exe;if(regular(file.c_str()))return file;}}}}}return {};
}
std::wstring search_installs(const Game* game){wchar_t exe[96],root[1024];u8_to_w(game->exe,exe,96);if(!exe[0]){std::string derived;for(const unsigned char* c=(const unsigned char*)game->name;*c;c++)if((*c>='a'&&*c<='z')||(*c>='A'&&*c<='Z')||(*c>='0'&&*c<='9'))derived+=(char)*c;if(derived.empty()||derived.size()>80)return {};derived+=".exe";u8_to_w(derived.c_str(),exe,96);}if(!_wcsicmp(exe,L"game.exe")||!_wcsicmp(exe,L"main.exe")||!_wcsicmp(exe,L"launcher.exe"))return {};
 std::vector<std::pair<std::wstring,int>> folders;if(SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_PERSONAL,NULL,SHGFP_TYPE_CURRENT,root)))folders.push_back({root,0});DWORD drives=GetLogicalDrives();for(int i=0;i<26;i++)if(drives&(1u<<i)){wchar_t drive[4]={(wchar_t)(L'A'+i),L':',L'\\',0};if(GetDriveTypeW(drive)!=DRIVE_FIXED)continue;for(const wchar_t* sub:{L"Games",L"Jogos",L"Emuladores",L"Emulators"})folders.push_back({std::wstring(drive)+sub,0});}
 for(size_t i=0;i<folders.size()&&i<192;i++){auto found=in_root(folders[i].first,exe);if(!found.empty())return found;if(folders[i].second>=3)continue;WIN32_FIND_DATAW info;auto pattern=folders[i].first+L"\\*";HANDLE find=FindFirstFileW(pattern.c_str(),&info);if(find==INVALID_HANDLE_VALUE)continue;do{if(!(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)||info.cFileName[0]==L'.'||!_wcsicmp(info.cFileName,L"node_modules")||!_wcsicmp(info.cFileName,L"AppData")||!_wcsicmp(info.cFileName,L"venv"))continue;if(folders.size()>=192)break;folders.push_back({folders[i].first+L"\\"+info.cFileName,folders[i].second+1});}while(FindNextFileW(find,&info));FindClose(find);}return {};
}
std::wstring find_executable(const Game* game){wchar_t sidecar[1024];char raw[4096]={0};if(!location(game,sidecar))return {};FILE* file=_wfopen(sidecar,L"rb");if(file){size_t n=fread(raw,1,sizeof(raw)-1,file);fclose(file);wchar_t path[1024];if(n&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw,-1,path,1024)&&regular(path)){wchar_t expected[96];u8_to_w(game->exe,expected,96);const wchar_t* leaf=wcsrchr(path,L'\\');if(!expected[0]||!_wcsicmp(leaf?leaf+1:path,expected))return path;}}
 wchar_t path[1024],parent[1024],exe[96];u8_to_w(game->exe,exe,96);wcscpy_s(parent,1024,game->path);for(int i=0;i<8;i++){wchar_t* slash=wcsrchr(parent,L'\\');if(!slash)break;*slash=0;auto found=in_root(parent,exe);if(!found.empty())return found;}
 if(game->steam_id){for(REGSAM view:{KEY_WOW64_64KEY,KEY_WOW64_32KEY}){wchar_t key[256];_snwprintf_s(key,256,_TRUNCATE,L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Steam App %u",game->steam_id);HKEY h;if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,key,0,KEY_READ|view,&h)==ERROR_SUCCESS){DWORD size=sizeof(path),type=0;LONG rc=RegQueryValueExW(h,L"DisplayIcon",NULL,&type,(BYTE*)path,&size);RegCloseKey(h);if(rc==ERROR_SUCCESS&&(type==REG_SZ||type==REG_EXPAND_SZ)){path[1023]=0;std::wstring p(path);if(!p.empty()&&p[0]==L'"'){auto quote=p.find(L'"',1);if(quote!=std::wstring::npos)p=p.substr(1,quote-1);}else{auto comma=p.rfind(L',');if(comma!=std::wstring::npos)p.resize(comma);}if(regular(p.c_str()))return p;}}}}
 return search_installs(game);
}
}
extern "C" void media_remember_executable(const Game* game,const char* selected,const char* installation){wchar_t full[1024]={0},root[1024],leaf[96],sidecar[1024],temp[1100];u8_to_w(selected,full,1024);if(!(full[0]&&full[1]==L':')&&installation&&installation[0]){u8_to_w(installation,root,1024);u8_to_w(game->exe,leaf,96);ss_path_join(root,leaf,full,1024);if(!regular(full)){wchar_t bin[1024];ss_path_join(root,L"bin",bin,1024);ss_path_join(bin,leaf,full,1024);}}if(!regular(full))return;const wchar_t* ext=wcsrchr(full,L'.');if(!ext||(_wcsicmp(ext,L".exe")&&_wcsicmp(ext,L".ico")))return;char raw[4096];w_to_u8(full,raw,sizeof(raw));if(!location(game,sidecar))return;_snwprintf_s(temp,1100,_TRUNCATE,L"%ls.new",sidecar);FILE* file=_wfopen(temp,L"wb");if(file){int ok=fwrite(raw,1,strlen(raw),file)==strlen(raw);if(fclose(file))ok=0;if(ok)MoveFileExW(temp,sidecar,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);DeleteFileW(temp);}}
extern "C" void media_game_icon(const Game* game,SB* out){if(catalog_game_icon(game,out))return;if(catalog_is_emulated_game(game)){sb_puts(out,"{\"ok\":false,\"unavailable\":true}");return;}static SRWLOCK lock=SRWLOCK_INIT;static ULONG_PTR gdiplus=0;AcquireSRWLockExclusive(&lock);if(!gdiplus){Gdiplus::GdiplusStartupInput input;Gdiplus::GdiplusStartup(&gdiplus,&input,NULL);}auto path=find_executable(game);HICON large=NULL,smallIcon=NULL;if(!path.empty()&&!ExtractIconExW(path.c_str(),0,&large,&smallIcon,1)){SHFILEINFOW info={};if(SHGetFileInfoW(path.c_str(),0,&info,sizeof(info),SHGFI_ICON|SHGFI_LARGEICON))large=info.hIcon;}if(path.empty()||(!large&&!smallIcon)){sb_puts(out,"{\"ok\":false,\"unavailable\":true}");ReleaseSRWLockExclusive(&lock);return;}Gdiplus::Bitmap* bitmap=Gdiplus::Bitmap::FromHICON(large?large:smallIcon);IStream* stream=NULL;bool ok=false;if(bitmap&&CreateStreamOnHGlobal(NULL,TRUE,&stream)==S_OK){CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};if(bitmap->Save(stream,&png,NULL)==Gdiplus::Ok){HGLOBAL buffer;if(GetHGlobalFromStream(stream,&buffer)==S_OK){void* bytes=GlobalLock(buffer);STATSTG stat={};stream->Stat(&stat,STATFLAG_NONAME);DWORD n=(DWORD)stat.cbSize.QuadPart,len=0;if(bytes&&n&&n<131072&&CryptBinaryToStringA((BYTE*)bytes,n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,NULL,&len)){std::vector<char> encoded(len);if(CryptBinaryToStringA((BYTE*)bytes,n,CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF,encoded.data(),&len)){sb_puts(out,"{\"ok\":true,\"image\":\"data:image/png;base64,");sb_puts(out,encoded.data());sb_puts(out,"\"}");ok=true;}}if(bytes)GlobalUnlock(buffer);}}stream->Release();}delete bitmap;if(large)DestroyIcon(large);if(smallIcon)DestroyIcon(smallIcon);if(!ok)sb_puts(out,"{\"ok\":false,\"unavailable\":true}");ReleaseSRWLockExclusive(&lock);}



#ifndef SS_CONSOLE
namespace {
DWORD audio_thread_id;HANDLE audio_ready;
DWORD WINAPI audio_thread(void*){CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);MSG message;PeekMessageW(&message,NULL,WM_USER,WM_USER,PM_NOREMOVE);SetEvent(audio_ready);ULONGLONG last=0;int previous=-1;const wchar_t* files[]={L"startup.mp3",L"new-save.mp3",L"toast.mp3",L"error.mp3"};
 while(GetMessageW(&message,NULL,0,0)>0){if(message.message!=WM_APP+73){TranslateMessage(&message);DispatchMessageW(&message);continue;}unsigned kind=(unsigned)message.wParam;if(kind>=4)continue;Preferences p=preferences_get();if(!p.sounds_enabled||!p.sound_volume)continue;ULONGLONG now=GetTickCount64();if((now-last<900&&previous==(int)kind)||(now-last<2200&&previous==1&&kind==2))continue;
 wchar_t root[1024],path[1200],command[1400];GetModuleFileNameW(NULL,root,1024);wchar_t* slash=wcsrchr(root,L'\\');if(!slash)continue;*slash=0;_snwprintf_s(path,1200,_TRUNCATE,L"%ls\\webui\\audio\\%ls",root,files[kind]);mciSendStringW(L"close savesync_audio",NULL,0,NULL);_snwprintf_s(command,1400,_TRUNCATE,L"open \"%ls\" type mpegvideo alias savesync_audio",path);MCIERROR error=mciSendStringW(command,NULL,0,NULL);if(!error){_snwprintf_s(command,1400,_TRUNCATE,L"setaudio savesync_audio volume to %d",p.sound_volume*10);mciSendStringW(command,NULL,0,NULL);error=mciSendStringW(L"play savesync_audio",NULL,0,NULL);}if(error)LOGW("audio: playback unavailable (%lu)",(unsigned long)error);last=now;previous=(int)kind;
 }mciSendStringW(L"close savesync_audio",NULL,0,NULL);CoUninitialize();return 0;
}
}
#endif
extern "C" int media_sound(const char* kind){int code=!strcmp(kind,"startup")?0:!strcmp(kind,"new-save")?1:!strcmp(kind,"toast")?2:!strcmp(kind,"error")?3:-1;if(code<0)return 0;
#ifdef SS_CONSOLE
 return 1;
#else
 Preferences p=preferences_get();if(!p.sounds_enabled||!p.sound_volume)return 1;static SRWLOCK initialization=SRWLOCK_INIT;AcquireSRWLockExclusive(&initialization);if(!audio_thread_id){audio_ready=CreateEventW(NULL,TRUE,FALSE,NULL);if(audio_ready){HANDLE thread=CreateThread(NULL,0,audio_thread,NULL,0,&audio_thread_id);if(thread){CloseHandle(thread);WaitForSingleObject(audio_ready,2000);}else{CloseHandle(audio_ready);audio_ready=NULL;audio_thread_id=0;}}}int ok=audio_thread_id&&PostThreadMessageW(audio_thread_id,WM_APP+73,(WPARAM)code,0);ReleaseSRWLockExclusive(&initialization);return ok;
#endif
}
