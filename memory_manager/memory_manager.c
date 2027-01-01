#include "memory_manager.h"
#include <stdlib.h>

// Pointers are hold in a linked list
typedef struct AllocationNode
{
    void* ptr;
    struct AllocationNode* next;
}AllocationNode;

static AllocationNode* allocation_list = NULL;

void* safe_malloc(size_t size) {
    void* p = malloc(size);
    AllocationNode* node = malloc(sizeof(AllocationNode));

    if (!p) 
        return NULL;
    if (!node) {
        free(p);
        return NULL;
    }

    node->ptr = p;
    node->next = allocation_list;
    allocation_list = node;

    return p;
}

void global_cleanup() {
    AllocationNode* current = allocation_list;
    AllocationNode* temp;
    while (current != NULL) {
        temp = current;
        free(current->ptr);
        current = current->next;
        free(temp);
        temp = NULL;
    }
    allocation_list = NULL;
}

void* safe_realloc(void* ptr, size_t new_size) {
    if (ptr == NULL) {
        return safe_malloc(new_size);
    }

    if (new_size == 0) {
        safe_free(ptr);
        return NULL;
    }

    AllocationNode* current = allocation_list;

    while (current != NULL) {
        if (current->ptr == ptr) {
            void* new_ptr = realloc(ptr, new_size);
            
            if (new_ptr == NULL) {
                return NULL; 
            }

            current->ptr = new_ptr;
            return new_ptr;
        }
        current = current->next;
    }
    return NULL;
}

void safe_free(void* ptr) {
    AllocationNode* current = allocation_list;
    AllocationNode* prev = NULL;

    if (ptr == NULL)
        return;

    while (current != NULL) {
        if (current->ptr == ptr) {
            if (prev != NULL) {
                prev->next = current->next;
            }
            else {
                // For first pointer
                allocation_list = current->next;
            }
            free(current->ptr);
            free(current);
            return;
        }

        prev = current;
        current = current->next;
    }
}