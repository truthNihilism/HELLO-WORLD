#ifndef __LIST_H__
#define __LIST_H__
#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

typedef struct list_head
{
    struct list_head *prev, *next;
} list_t;

#define LIST_INITIALIZER(name)  {&(name), &(name)}
#define LIST_HEAD(name)         list_t name = LIST_INITIALIZER(name)

#define list_entry(node, type, member) \
    ((type*)((char *)(node) - offsetof(type, member)))

#define list_head_entry(list, type, member) \
    list_entry((list)->next, type, member)

#define list_tail_entry(list, type, member) \
    list_entry((list)->prev, type, member)

#define list_next_entry(entp, member) \
    list_entry((entp)->member.next, typeof(*(entp)), member)

#define list_prev_entry(entp, member) \
    list_entry((entp)->member.prev, typeof(*(entp)), member)

#define list_foreach(node, list) \
    for(node = (list)->next; node != list; node = node->next)

#define list_foreach_r(node, list) \
    for(node = (list)->prev; node != list; node = node->prev)

#define list_foreach_s(node, temp, list) \
    for(node = (list)->next, temp = node->next; node != list; \
        node = temp, temp = temp->next)

#define list_foreach_sr(node, temp, list) \
    for(node = (list)->prev, temp = node->prev; node != list; \
        node = temp, temp = temp->prev)

#define list_foreach_entry(entp, list, member) \
    for(entp = list_head_entry(list, typeof(*entp), member); &entp->member != list; \
        entp = list_next_entry(entp, member))

#define list_foreach_entry_r(entp, list, member) \
    for(entp = list_tail_entry(list, typeof(*entp), member); &entp->member != list; \
        entp = list_prev_entry(entp, member))

#define list_foreach_entry_s(entp, temp, list, member) \
    for(entp = list_head_entry(list, typeof(*entp), member), \
        temp = list_next_entry(entp, member); &entp->member != list; \
        entp = temp, temp = list_next_entry(temp, member))

#define list_foreach_entry_sr(entp, temp, list, member) \
    for(entp = list_tail_entry(list, typeof(*entp), member), \
        temp = list_prev_entry(entp, member); &entp->member != list; \
        entp = temp, temp = list_prev_entry(temp, member))

#define list_get_head_entry(list, type, member) ({\
    list_t *_node = list_get_head(list); \
    _node ? list_entry(_node, type, member) : 0;})
    
#define list_get_tail_entry(list, type, member) ({\
    list_t *_node = list_get_tail(list); \
    _node ? list_entry(_node, type, member) : 0;})

#define list_add_head(list, new)        list_add_behind(list, new)
#define list_add_tail(list, new)        list_add_before(list, new)
#define list_join_head(list1, list2)    list_join_behind(list1, list2)
#define list_join_tail(list1, list2)    list_join_before(list1, list2)

#define list_get_first(list)            list_get_head(list)
#define list_get_last(list)             list_get_tail(list)
#define list_insert_after(list, node)   list_add_head(list, node)
#define list_insert_before(list, node)  list_add_tail(list, node)


static inline void
list_init(list_t *list)
{
    list->prev = list;
    list->next = list;
}

static inline int
list_empty(const list_t *list)
{
    return list->next == list;
}

static inline int
list_is_tail(const list_t *list, const list_t *node)
{
    return list->prev == node;
}

static inline int
list_is_head(const list_t *list, const list_t *node)
{
    return list->next == node;
}

static inline void
list_add(list_t *prev, list_t *next, list_t *new)
{
    new->next = next;
    new->prev = prev;
    prev->next = new;
    next->prev = new;
}

static inline void
list_add_before(list_t *node, list_t *new)
{
    list_add(node->prev, node, new);
}

static inline void
list_add_behind(list_t *node, list_t *new)
{
    list_add(node, node->next, new);
}

static inline void
list_del(list_t *node)
{
    node->prev->next = node->next;
    node->next->prev = node->prev;
}

static inline void
list_del_init(list_t *node)
{
    list_del(node);
    list_init(node);
}

static inline void
list_replace(list_t *old, list_t *new)
{
    new->next = old->next;
    new->next->prev = new;
    new->prev = old->prev;
    new->prev->next = new;
}

static inline void
list_replace_init(list_t *old, list_t *new)
{
    list_replace(old, new);
    list_init(old);
}

static inline void 
list_join(list_t *prev, list_t *next, list_t *list)
{
    if (!list_empty(list)) {
        list_t *head = list->next;
        list_t *tail = list->prev;        
        head->prev = prev;
        tail->next = next;
        prev->next = head;
        next->prev = tail;
    }
}

static inline void
list_join_before(list_t *node, list_t *list)
{
    list_join(node->prev, node, list);
}

static inline void
list_join_behind(list_t *node, list_t *list)
{
    list_join(node, node->next, list);
}

static inline list_t*
list_get_head(list_t *list)
{
    list_t *node = list->next;
    return (node == list) ? 0 : ({list_del(node); node;});
}

static inline list_t*
list_get_tail(list_t *list)
{
    list_t *node = list->prev;
    return (node == list) ? 0 : ({list_del(node); node;});
}

static inline int
list_count(list_t *list)
{
    list_t *node;
    int count = 0;
	list_foreach(node, list) count++;
    return count;
}


#ifdef __cplusplus
}
#endif
#endif

