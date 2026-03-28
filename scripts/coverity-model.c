/* SPDX-License-Identifier: Apache-2.0
 *
 * Coverity modeling file for BAC CubeSat flight-segment.
 *
 * This file teaches Coverity about Zephyr and libcsp APIs that it
 * does not know about natively. It is NOT compiled — only parsed
 * by the Coverity analysis engine.
 *
 * See: https://scan.coverity.com/tune
 */

/* Zephyr k_sleep never returns NULL and always succeeds */
void k_sleep(int ms) {
    __coverity_sleep__();
}

/* Zephyr k_sem_take can timeout — return value must be checked */
int k_sem_take(void *sem, int timeout) {
    int result;
    if (result == 0) {
        /* success */
    }
    return result;
}

/* libcsp csp_buffer_get may return NULL */
void *csp_buffer_get(unsigned int size) {
    void *p;
    return p; /* may be NULL — caller must check */
}

/* libcsp csp_connect may return NULL */
void *csp_connect(int prio, int dst, int dport, int timeout, int flags) {
    void *p;
    return p; /* may be NULL — caller must check */
}

/* libcsp csp_read may return NULL */
void *csp_read(void *conn, int timeout) {
    void *p;
    return p; /* may be NULL — caller must check */
}

/* libcsp csp_buffer_free releases memory */
void csp_buffer_free(void *p) {
    __coverity_free__(p);
}
