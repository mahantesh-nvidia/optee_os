/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2014, Linaro Limited
 * Copyright (c) 2026, NVIDIA CORPORATION & AFFILIATES.
 */

#ifndef PLATFORM_CONFIG_H
#define PLATFORM_CONFIG_H

#include <mm/generic_ram_layout.h>
#include <stdint.h>

/* Make stacks aligned to data cache line length */
#define STACK_ALIGNMENT			64

/*
 * NVIDIA TH500 (tegra-class): primary PL011 @ 0x0c280000 (SatMC / Linux uartc).
 * GIC SPI 114 -> PPI/SGI mapping uses INTID 32 + SPI on standard GIC.
 * Confirm INTID against your SoC IFIDR / kernel DTS if RX IRQ misbehaves.
 */
#define GIC_BASE			0x2c000000
#define UARTC_BASE			0x0c280000
#define IT_UARTC_SPI			114
#define IT_CONSOLE_UART			(32 + IT_UARTC_SPI)

#define CONSOLE_UART_BASE		UARTC_BASE
#define CONSOLE_UART_CLK_IN_HZ		408000000

/*
 * TH500: same DRAM map as FVP reference for manifest / discovery; no TZCDRAM.
 */
#define DRAM0_BASE			0x80000000
#define DRAM0_SIZE			0x7f000000

#define DRAM1_BASE			0x880000000UL
#define DRAM1_SIZE			0x180000000UL

#define GICC_OFFSET			0x0
#define GICD_OFFSET			0x3000000
#ifdef CFG_ARM_GICV3
#define GIC_REDIST_BASE			0x2F100000
#define GIC_REDIST_SIZE			0x00100000
#endif

#define GICD_BASE			(GIC_BASE + GICD_OFFSET)
#define GICC_BASE			(GIC_BASE + GICC_OFFSET)

#ifndef UART_BAUDRATE
#define UART_BAUDRATE			115200
#endif
#ifndef CONSOLE_BAUDRATE
#define CONSOLE_BAUDRATE		UART_BAUDRATE
#endif

#endif /* PLATFORM_CONFIG_H */
