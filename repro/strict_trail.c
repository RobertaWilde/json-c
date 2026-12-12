#include <stdio.h>
#include <json.h>
#include <string.h>
#include <json_tokener.h>
static void t(int flags, const char* s){
  struct json_tokener* tk=json_tokener_new();
  json_tokener_set_flags(tk, flags);
  size_t n=strlen(s)+1;
  struct json_object* o=json_tokener_parse_ex(tk,s,(int)n);
  printf("flags=%d %-12s err=%d %s\n",flags,s,json_tokener_get_error(tk),o?json_object_to_json_string(o):"");
  if(o)json_object_put(o);
  json_tokener_free(tk);
}
int main(void){
  const char* cs[]={"123abc","truex","\"s\"junk","null1","[1]2","{\"a\":1}x","1 2"};
  for(size_t i=0;i<7;i++){t(0,cs[i]);t(JSON_TOKENER_STRICT,cs[i]);}
  return 0;
}
