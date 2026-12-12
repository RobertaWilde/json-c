#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include <json.h>
#include <json_util.h>
int main(void){
  int fd=open("/tmp/jc_empty2",O_RDWR|O_CREAT|O_TRUNC,0600);
  struct json_object*o=json_object_from_fd(fd);
  printf("empty file -> %p err=%s\n",(void*)o,json_util_get_last_err()?json_util_get_last_err():"none");
  close(fd);
  return 0;
}
