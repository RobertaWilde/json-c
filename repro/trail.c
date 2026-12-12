#include <stdio.h>
#include <json.h>
#include <json_tokener.h>
int main(void){
  const char *cases[] = {"null123", "123abc", "truex", "\"s\"junk", "1 2", "[1]2", "{\"a\":1}x"};
  for (size_t i=0;i<sizeof(cases)/sizeof(cases[0]);i++){
    struct json_object *o = json_tokener_parse(cases[i]);
    printf("%-12s -> %s\n", cases[i], o?json_object_to_json_string(o):"(rejected)");
    if(o) json_object_put(o);
  }
  return 0;
}
