#ifndef ATOM_RING_H
#define ATOM_RING_H

#include <stdint.h>
#include "atom_ring_types.h"

// NOTE: they return non-negative bytes read on success, negative error codes on failure
// TODO: return negative error code failures
// NOTE: both() allow for multiple readers & writers simultaneously.
// if there's a bug it's probably something to do with how write/readable is calculated mid-transaction_S_

int32_t atom_ring_write(struct atom_ring* ring, void* src, const int32_t size);
int32_t atom_ring_read(struct atom_ring* ring, void* dest, const int32_t size);

int32_t atom_ring_n_write(struct atom_ring* ring, void* src, const int32_t n, const int32_t elem_size);

/* int32_t atom_ring_flush(struct atom_ring* ring, void (*flush)(struct atom_ring* ring)); */
int32_t atom_ring_flush(struct atom_ring* ring, atom_ring_flush_func flush);

int32_t atom_ring_concurrent_write(struct atom_ring* ring, void* src, const int32_t size);
int32_t atom_ring_concurrent_read(struct atom_ring* ring, void* dest, const int32_t size);

int32_t atom_ring_flushing_concurrent_write(struct atom_ring* ring, void* src, const int32_t size, atom_ring_flush_func flush);
void* atom_ring_flushing_alloc_no_tail_update(struct atom_ring* ring, int32_t* tail0, int32_t* tail1, const int32_t size, atom_ring_flush_func flush);


void atom_ring_evict_all(struct atom_ring* ring);

#endif /* End ATOM_RING_H */
