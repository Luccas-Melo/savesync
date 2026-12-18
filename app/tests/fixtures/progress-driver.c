#include "progress.h"
#include <stdio.h>
#include <string.h>
static void emit(void){SB out;sb_init(&out);progress_json(&out);puts(out.buf);fflush(stdout);sb_free(&out);}
static DWORD WINAPI foreign(LPVOID unused){(void)unused;progress_stage("incorrect");progress_transfer_update(999);progress_end(0);emit();return 0;}
int main(int argc,char** argv){int i;if(argc>1&&!strcmp(argv[1],"hold")){HANDLE lock=ss_engine_acquire();if(!lock)return 2;puts("locked");fflush(stdout);Sleep(2500);ss_engine_release(lock);return 0;}
progress_begin("game-id","Teste \"especial\"","sync");progress_stage("uploading");progress_transfer_begin("upload",1000);progress_transfer_resume(600);Sleep(600);progress_transfer_update(800);progress_retry(1,750);emit();{HANDLE thread=CreateThread(NULL,0,foreign,NULL,0,NULL);WaitForSingleObject(thread,2000);CloseHandle(thread);}progress_retry(0,0);progress_transfer_update(5000);emit();progress_end(1);emit();for(i=0;i<10;i++){progress_begin("next","Outro jogo","sync");progress_end(i%6);}emit();return 0;}
