#include <stdio.h>
#include <stdlib.h>
int main(void){const char* log=getenv("SAVESYNC_OFFLINE_LOG");if(log){FILE* file=fopen(log,"ab");if(file){fputs("transport invoked\n",file);fclose(file);}}return 1;}
