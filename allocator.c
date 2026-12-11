#include "allocator.h"
#include <stddef.h>
#include <sys/mman.h>
#include <stdint.h>

#define CHUNK_SIZE 16384u

typedef union header{
	struct{
	size_t size;
	unsigned is_free;
	union header *next;
	}s;
	char stub[16]__attribute__((aligned(16)));
}header_t;

#define NUM_CLASSES 4

static const size_t class_sizes[NUM_CLASSES]={16,256,4096,8192};

static header_t *free_lists[NUM_CLASSES];

static size_t get_class(size_t size){
	for(size_t i=0; i<NUM_CLASSES; i++){
		if(size <= class_sizes[i]){
			return i;
		}
	}
	return NUM_CLASSES;
}
void pm_init(){
	for(size_t i=0; i<NUM_CLASSES;i++){
		free_lists[i]=NULL;	
	}
}
static int refill(size_t i){
	size_t stride=sizeof(header_t)+class_sizes[i];
	size_t count=CHUNK_SIZE/stride;
	
	char *chunk=mmap(NULL,CHUNK_SIZE,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
	
	if(chunk==MAP_FAILED){
	return 0;
	}
	for(size_t j=0;j<count;j++){
		header_t *h=(header_t *)(chunk+j*stride);

		h->s.size=class_sizes[i];
		h->s.is_free=1;
		h->s.next=free_lists[i];

		free_lists[i]=h;
	}
	return 1;
}
void *pm_malloc(size_t size){
	if(size==0){
		return NULL;
	}
	if (size>SIZE_MAX - sizeof(header_t)){
		return NULL;
	}
	size_t i=get_class(size);

	if(i==NUM_CLASSES){
		header_t *h=mmap(NULL,
		sizeof(header_t)+size,
		PROT_READ|PROT_WRITE,
		MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
		if(h==MAP_FAILED){
			return NULL;
		}
		h->s.size=size;
		h->s.is_free=0;
		h->s.next=NULL;
		
		return h+1;
	}
	if(free_lists[i]==NULL){
		if(!refill(i)){
			return NULL;
		}
	}
	header_t *h=free_lists[i];
	free_lists[i]=h->s.next;
	
	h->s.is_free=0;
	h->s.next=NULL;

	return h+1;
}
void pm_free(void *ptr){
	if(ptr==NULL){
		return;
	}
	header_t *h=(header_t *)ptr - 1;

	size_t i=get_class(h->s.size);

	if(i==NUM_CLASSES){
		munmap(h,sizeof(header_t)+h->s.size);
		return;
	}
	h->s.is_free=1;
	h->s.next=free_lists[i];

	free_lists[i]=h;	
}
