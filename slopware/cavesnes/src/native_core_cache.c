/* Pure foreground cache planning. Never evict tiles named by hardware OAM/BGs. */
#include "native_core_cache.h"
#include <string.h>
static uint8_t hash(uint16_t k){return (uint8_t)(k^(k>>8));}
static uint8_t bit(const uint8_t *p,uint16_t n){return (p[n>>3]>>(n&7))&1;}
static void pin(uint8_t *p,uint16_t n){p[n>>3]|=(uint8_t)(1u<<(n&7));}
void cs_core_cache_reset(CSCoreCache *c){memset(c,255,2560);memset(c->plan,0,128);c->cursor=1;cs_core_cache_seed(c,0,0);}
uint16_t cs_core_cache_find(const CSCoreCache *c,uint16_t k){
 uint16_t at=c->head[hash(k)];
 while(at!=CS_CORE_NONE){if(c->key[at]==k)return at;at=c->next[at];}
 return CS_CORE_NONE;
}
void cs_core_cache_seed(CSCoreCache *c,uint16_t slot,uint16_t k){
 uint8_t bucket=hash(k);c->key[slot]=k;c->next[slot]=c->head[bucket];c->head[bucket]=slot;
}
static void evict(CSCoreCache *c,uint16_t slot){
 uint16_t k=c->key[slot],at,previous=CS_CORE_NONE;uint8_t bucket;
 if(k==CS_CORE_NONE)return;
 bucket=hash(k);at=c->head[bucket];
 while(at!=slot){previous=at;at=c->next[at];}
 if(previous==CS_CORE_NONE)c->head[bucket]=c->next[slot];else c->next[previous]=c->next[slot];
}
uint8_t cs_core_cache_plan(CSCoreCache *c,const uint8_t *gpu,const uint16_t *map){
 uint16_t i,slot,k,tries;
 memset(c->plan,0,64);memset(c->dirty,0,64);
 pin(c->plan,0); /* Blank is always resident; do not hash every empty cell. */
 for(i=0;i<1024;i++){
  k=map[i]&16383u;if(!k)continue;slot=cs_core_cache_find(c,k);if(slot!=CS_CORE_NONE)pin(c->plan,slot);
 }
 for(i=0;i<1024;i++){
  k=map[i]&16383u;if(!k)continue;slot=cs_core_cache_find(c,k);if(slot!=CS_CORE_NONE)continue;
  slot=c->cursor;
  for(tries=0;tries<CS_CORE_CACHE_SLOTS;tries++){
   if(!bit(gpu,slot)&&!bit(c->plan,slot))break;
   if(++slot==CS_CORE_CACHE_SLOTS)slot=0;
  }
  if(tries==CS_CORE_CACHE_SLOTS)return 0;
  evict(c,slot);cs_core_cache_seed(c,slot,k);pin(c->plan,slot);pin(c->dirty,slot);
  c->cursor=slot+1;if(c->cursor==CS_CORE_CACHE_SLOTS)c->cursor=0;
 }
 return 1;
}
