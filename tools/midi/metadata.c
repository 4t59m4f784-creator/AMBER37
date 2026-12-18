#include <stdio.h>
#include "konsequent.h"
#include "tables.h"
int main(void){
 for(int i=0;i<P_QUALITY;i++){
  const ks_param_t *p=&KS_PARAMS[i];
  printf("%s\t%u",p->name,p->kind);
  for(int c=0;p->kind==PK_CHOICE && c<p->count;c++)printf("\t%s",p->choice[c]);
  puts("");
 }
 for(int i=0;i<128;i++)if(am_cc[i])printf("CC\t%d\t%d\n",i,am_cc[i]-1);
 for(int i=0;i<119;i++)if(am_nr[i])printf("NR\t%d\t%d\n",402+i,am_nr[i]-1);
}
