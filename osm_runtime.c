/*
 * Copyright 2026 Praveen Vaddadi <thynktank@gmail.com>
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-8.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#define OSM_MAX_WORKERS 8
typedef long (*osm_fn1_t)(long);
struct osm_task {
    osm_fn1_t fn;
    long arg;
    long result;
};

static atomic_int osm_active = 0;

static void *osm_thread_main(void *p) {
    struct osm_task *t = (struct osm_task *)p;
    t->result = t->fn(t->arg);
    return NULL;
}
void osm_pair(osm_fn1_t fn, long a, long b, long *out_a, long *out_b) {
    int active = atomic_load_explicit(&osm_active, memory_order_relaxed);
    int reserved = 0;
    while (active < OSM_MAX_WORKERS) {
        if (atomic_compare_exchange_weak_explicit(
                &osm_active, &active, active + 1, memory_order_acq_rel,
                memory_order_relaxed)) {
            reserved = 1;
            break;
        }
    }
    if (!reserved) {
        *out_a = fn(a);
        *out_b = fn(b);
        return;
    }
    struct osm_task task;
    task.fn = fn;
    task.arg = a;
    task.result = 0;
    pthread_t tid;
    int rc = pthread_create(&tid, NULL, osm_thread_main, &task);
    if (rc == 0) {
        *out_b = fn(b);
        pthread_join(tid, NULL);
        *out_a = task.result;
    } else {
        *out_a = fn(a);
        *out_b = fn(b);
    }
    atomic_fetch_sub_explicit(&osm_active, 1, memory_order_acq_rel);
}
