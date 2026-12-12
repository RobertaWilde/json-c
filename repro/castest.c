#include <locale.h>
int main(void){
  locale_t a=(locale_t)0; locale_t b=(locale_t)1;
  locale_t old=__sync_val_compare_and_swap(&a,(locale_t)0,b);
  return old!=0;
}
