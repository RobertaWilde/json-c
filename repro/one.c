#include <stdio.h>
#include <json.h>
#include <string.h>
#include <json_tokener.h>
int main(int c,char**v){
  struct json_tokener*t=json_tokener_new();
  json_tokener_set_flags(t, JSON_TOKENER_STRICT);
  struct json_object*o=json_tokener_parse_ex(t,v[1],(int)strlen(v[1]));
  printf("err=%d end=%zu\n",json_tokener_get_error(t),json_tokener_get_parse_end(t));
  if(o)json_object_put(o);
  json_tokener_free(t);
  return 0;
}
