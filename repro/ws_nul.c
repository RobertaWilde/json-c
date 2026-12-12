#include <string.h>
#include <stdio.h>
#include <json.h>
#include <json_tokener.h>
static void t(const char*s,size_t n,int flags){
  struct json_tokener*tk=json_tokener_new();
  json_tokener_set_flags(tk,flags);
  struct json_object*o=json_tokener_parse_ex(tk,s,(int)n);
  printf("n=%zu flags=%d err=%d end=%zu\n",n,flags,json_tokener_get_error(tk),json_tokener_get_parse_end(tk));
  if(o)json_object_put(o);
  json_tokener_free(tk);
}
int main(void){
  // exact buffers, trailing whitespace without NUL
  const char*a="123   "; t(a,6,0); t(a,6,JSON_TOKENER_STRICT);
  const char*b="[1]  "; t(b,5,0);
  const char*c="  "; t(c,2,0);
  const char*d="1//\n"; t(d,4,0);
  return 0;
}
