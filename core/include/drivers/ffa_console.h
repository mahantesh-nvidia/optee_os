/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2024-2025, NVIDIA CORPORATION
 */

#ifndef FFA_CONSOLE_H
#define FFA_CONSOLE_H

#ifdef CFG_FFA_CONSOLE
/*
 * Initialize console which uses FFA_CONSOLE_LOG of hafnium.
 */
void ffa_console_init(void);
#if defined(CFG_CORE_SEL2_SPMC)
/*
 * One-shot FFA_CONSOLE_LOG before OP-TEE enables aborts or console_init.
 * Requires a valid stack (call from entry_a64.S after set_sp).
 */
void ffa_console_early_spmc_ping(void);
/*
 * One-shot FFA_CONSOLE_LOG of VBAR_EL1 (bring-up). Pass the same value
 * written in entry_a64.S (caller preserves it in x23 until here).
 */
void ffa_console_early_vbar(unsigned long vbar);
#endif
#else
static inline void ffa_console_init(void)
{
}
#if defined(CFG_CORE_SEL2_SPMC)
static inline void ffa_console_early_spmc_ping(void)
{
}
static inline void ffa_console_early_vbar(unsigned long vbar __unused)
{
}
#endif
#endif /* CFG_FFA_CONSOLE */

#endif /* FFA_CONSOLE_H */
