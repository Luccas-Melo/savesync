/* Strict, bounded request grammar before the permissive storage JSON reader. */
#pragma once
#include <windows.h>
#include <string.h>
typedef struct {const char* p;const char* end;} SsRequest;
static void ss_ws(SsRequest* r){while(r->p<r->end&&(*r->p==' '||*r->p=='\r'||*r->p=='\n'||*r->p=='\t'))r->p++;}
static int ss_hex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
static int ss_string(SsRequest* r,int key){
 if(r->p==r->end||*r->p++!='"')return 0;
 while(r->p<r->end){unsigned char c=(unsigned char)*r->p++;if(c=='"')return 1;if(c<32)return 0;if(c=='\\'){
  int k,value=0;if(key||r->p==r->end)return 0;c=(unsigned char)*r->p++;if(strchr("\"\\/bfnrt",c))continue;if(c!='u'||r->end-r->p<4)return 0;
  for(k=0;k<4;k++){int digit=ss_hex(*r->p++);if(digit<0)return 0;value=(value<<4)|digit;}if(!value)return 0;
 }}return 0;
}
static int ss_value(SsRequest* r,int depth){
 char c;ss_ws(r);if(depth>32||r->p==r->end)return 0;c=*r->p;
 if(c=='"')return ss_string(r,0);
 if(c=='{'||c=='['){char close=c=='{'?'}':']';const char* keys[128];int lengths[128],count=0;r->p++;ss_ws(r);if(r->p<r->end&&*r->p==close){r->p++;return 1;}
  for(;;){if(c=='{'){const char* start;int len,i;ss_ws(r);start=r->p;if(!ss_string(r,1))return 0;len=(int)(r->p-start);if(count>=128)return 0;for(i=0;i<count;i++)if(lengths[i]==len&&!memcmp(keys[i],start,len))return 0;keys[count]=start;lengths[count++]=len;ss_ws(r);if(r->p==r->end||*r->p++!=':')return 0;}
   if(!ss_value(r,depth+1))return 0;ss_ws(r);if(r->p==r->end)return 0;if(*r->p==close){r->p++;return 1;}if(*r->p++!=',')return 0;
  }
 }
 {const char* literal=c=='t'?"true":c=='f'?"false":c=='n'?"null":NULL;if(literal){size_t n=strlen(literal);if((size_t)(r->end-r->p)<n||memcmp(r->p,literal,n))return 0;r->p+=n;return 1;}}
 if(c=='-')r->p++;if(r->p==r->end)return 0;
 if(*r->p=='0')r->p++;else{if(*r->p<'1'||*r->p>'9')return 0;do{r->p++;}while(r->p<r->end&&*r->p>='0'&&*r->p<='9');}
 if(r->p<r->end&&*r->p=='.'){r->p++;if(r->p==r->end||*r->p<'0'||*r->p>'9')return 0;do{r->p++;}while(r->p<r->end&&*r->p>='0'&&*r->p<='9');}
 if(r->p<r->end&&(*r->p=='e'||*r->p=='E')){r->p++;if(r->p<r->end&&(*r->p=='+'||*r->p=='-'))r->p++;if(r->p==r->end||*r->p<'0'||*r->p>'9')return 0;do{r->p++;}while(r->p<r->end&&*r->p>='0'&&*r->p<='9');}
 return 1;
}
static int ss_api_request_ok(const char* text,int length){SsRequest r;int ok;if(!text||length<=0||length>=8192||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,length,NULL,0))return 0;r.p=text;r.end=text+length;ss_ws(&r);if(r.p==r.end||*r.p!='{')return 0;ok=ss_value(&r,0);ss_ws(&r);return ok&&r.p==r.end;}
