// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2016-2023, Linaro Limited
 * Copyright (c) 2014, STMicroelectronics International N.V.
 * Copyright (c) 2026, NVIDIA CORPORATION & AFFILIATES.
 */

#include <arm.h>
#include <config.h>
#include <console.h>
#include <drivers/gic.h>
#include <drivers/hfic.h>
#include <drivers/pl011.h>
#include <initcall.h>
#include <io.h>
#include <keep.h>
#include <kernel/interrupt.h>
#include <kernel/misc.h>
#include <kernel/notif.h>
#include <kernel/panic.h>
#include <kernel/spinlock.h>
#include <kernel/tee_common_otp.h>
#include <kernel/thread_spmc.h>
#include <kernel/virtualization.h>
#include <mm/core_memprot.h>
#include <mm/core_mmu.h>
#include <platform_config.h>
#include <stdint.h>
#include <trace.h>

/**
#define PSC_MBOX__MB2_BASE			0x0e830000
#define PSC_MBOX__MB2_SIZE			0x10000
#define PSC_MBOX__MB2_IN			0x800
#define PSC_MBOX__MB2_EXT_CTRL			0x4
#define PSC_MBOX__MB2_PSC_CTRL			0x8
#define PSC_MBOX__MB2_OUT			0x1000

#define PSC_FOURCC(a, b, c, d) \
	(((a) << 24U) | ((b) << 16U) | ((c) << 8U) | (d))
#define PSC_TASK_ID(a, b, c, d)		PSC_FOURCC(a, b, c, d)
#define PSC_MBOX_ATF_TEE_KDK_READ_CMD		PSC_TASK_ID('A', 'T', 'K', 'R')

#define MBOX_BUF_NWORDS			16U
#define PSC_MBOX_ACK_TIMEOUT			100000000

typedef struct {
	uint32_t data[MBOX_BUF_NWORDS];
} psc_mailbox_message_t;
**/
static struct pl011_data console_data __nex_bss;
static uint16_t console_notif_vm_id __nex_bss;
static uint16_t console_notif_backup_vm_id __nex_bss;

register_phys_mem_pgdir(MEM_AREA_IO_SEC, CONSOLE_UART_BASE, PL011_REG_SIZE);
register_ddr(DRAM0_BASE, DRAM0_SIZE);
register_ddr(DRAM1_BASE, DRAM1_SIZE);

#ifdef CFG_GIC
register_phys_mem_pgdir(MEM_AREA_IO_SEC, GICC_BASE, GIC_CPU_REG_SIZE);
register_phys_mem_pgdir(MEM_AREA_IO_SEC, GICD_BASE, GIC_DIST_REG_SIZE);
#ifdef GIC_REDIST_BASE
register_phys_mem_pgdir(MEM_AREA_IO_SEC, GIC_REDIST_BASE, GIC_REDIST_SIZE);
#endif

void boot_primary_init_intc(void)
{
#ifdef GIC_REDIST_BASE
	gic_init_v3(GIC_BASE + GICC_OFFSET, GIC_BASE + GICD_OFFSET,
		    GIC_REDIST_BASE);
#else
	gic_init(GIC_BASE + GICC_OFFSET, GIC_BASE + GICD_OFFSET);
#endif
	if (IS_ENABLED(CFG_CORE_SEL1_SPMC) &&
	    IS_ENABLED(CFG_CORE_ASYNC_NOTIF)) {
		size_t it = CFG_CORE_ASYNC_NOTIF_GIC_INTID;

		if (it >= GIC_SGI_SEC_BASE && it <= GIC_SGI_SEC_MAX)
			gic_init_donate_sgi_to_ns(it);
		thread_spmc_set_async_notif_intid(it);
	}
}

void boot_secondary_init_intc(void)
{
	gic_init_per_cpu();
}
#endif /* CFG_GIC */

#ifdef CFG_CORE_HAFNIUM_INTC
void boot_primary_init_intc(void)
{
	hfic_init();
}
#endif

/**
static bool add_mem_mapping(enum teecore_memtypes type, paddr_t paddr,
			    size_t len)
{
	bool ret = true;
	vaddr_t vaddr = (vaddr_t)phys_to_virt(paddr, type, len);

	if (!vaddr)
		ret = core_mmu_add_mapping(type, paddr, len);
	if (!ret)
		panic();

	return ret;
}

static void init_mem_mapping(void)
{
	static bool init;

	if (!init)
		init = true;
	else
		add_mem_mapping(MEM_AREA_IO_SEC, PSC_MBOX__MB2_BASE,
				PSC_MBOX__MB2_SIZE);
}
**/
void plat_console_init(void)
{
	//init_mem_mapping();
	pl011_init(&console_data, CONSOLE_UART_BASE, CONSOLE_UART_CLK_IN_HZ,
		   CONSOLE_BAUDRATE);
	register_serial_console(&console_data.chip);
}

/*
 * PL011 RX interrupt must be wired through a native GIC chip. With
 * CFG_CORE_HAFNIUM_INTC (S-EL2 SPMC), interrupt_get_main_chip() is HFIC,
 * which only supports Hafnium virtual INTIDs — not physical UART SPIs.
 * CFG_FFA_CONSOLE also skips this block because that path uses FFA for output.
 */
#if defined(CFG_GIC) && defined(IT_CONSOLE_UART) && \
	!(defined(CFG_WITH_ARM_TRUSTED_FW) && defined(CFG_ARM_GICV2)) && \
	!defined(CFG_SEMIHOSTING_CONSOLE) && !defined(CFG_FFA_CONSOLE)
static void read_console(void)
{
	struct serial_chip *cons = &console_data.chip;

	if (!cons->ops->getchar || !cons->ops->have_rx_data)
		return;

	while (cons->ops->have_rx_data(cons)) {
		int ch __maybe_unused = cons->ops->getchar(cons);

		DMSG("got 0x%x", ch);
	}
}

static uint16_t get_console_notif_vm_id(void)
{
	if (IS_ENABLED(CFG_NS_VIRTUALIZATION))
		return console_notif_vm_id;
	return 0;
}

static enum itr_return console_itr_cb(struct itr_handler *hdl __unused)
{
	if (notif_async_is_started(get_console_notif_vm_id())) {
		console_data.chip.ops->rx_intr_disable(&console_data.chip);
		notif_send_async(NOTIF_VALUE_DO_BOTTOM_HALF,
				 get_console_notif_vm_id());
	} else {
		read_console();
	}

	return ITRR_HANDLED;
}

static struct itr_handler console_itr __nex_data = {
	.it = IT_CONSOLE_UART,
	.flags = ITRF_TRIGGER_LEVEL,
	.handler = console_itr_cb,
};
DECLARE_KEEP_PAGER(console_itr);

static void atomic_console_notif(struct notif_driver *ndrv __unused,
				 enum notif_event ev, uint16_t vm_id)
{
	switch (ev) {
	case NOTIF_EVENT_STARTED:
		DMSG("Asynchronous notifications started, event %d (vm %#"PRIx16")",
		     (int)ev, vm_id);
		break;
	case NOTIF_EVENT_SHUTDOWN:
		DMSG("Shutting down partition, event %d (vm %#"PRIx16")",
		     (int)ev, vm_id);
		if (vm_id == console_notif_backup_vm_id)
			console_notif_backup_vm_id = 0;
		if (vm_id == console_notif_vm_id)
			console_notif_vm_id = console_notif_backup_vm_id;
		break;
	default:
		EMSG("Unknown event %d", (int)ev);
	}
}
DECLARE_KEEP_PAGER(atomic_console_notif);

static void yielding_console_notif(struct notif_driver *ndrv __unused,
				   enum notif_event ev)
{
	switch (ev) {
	case NOTIF_EVENT_DO_BOTTOM_HALF:
		if (IS_ENABLED(CFG_NS_VIRTUALIZATION) &&
		    console_notif_vm_id != virt_get_current_guest_id())
			break;
		read_console();
		console_data.chip.ops->rx_intr_enable(&console_data.chip);
		break;
	case NOTIF_EVENT_STOPPED:
		DMSG("Asynchronous notifications stopped");
		console_data.chip.ops->rx_intr_enable(&console_data.chip);
		break;
	default:
		EMSG("Unknown event %d", (int)ev);
	}
}

static unsigned int console_notif_lock __nex_bss __maybe_unused;
static struct notif_driver console_notif __nex_data = {
	.atomic_cb = atomic_console_notif,
	.yielding_cb = yielding_console_notif,
};

static TEE_Result init_console_itr(void)
{
	TEE_Result res = TEE_ERROR_GENERIC;
	bool have_itr_ctrl = console_data.chip.ops->rx_intr_enable &&
			     console_data.chip.ops->rx_intr_disable;

	res = interrupt_add_handler_with_chip(interrupt_get_main_chip(),
					      &console_itr);
	if (res)
		return res;

	interrupt_enable(console_itr.chip, console_itr.it);

	if (IS_ENABLED(CFG_CORE_ASYNC_NOTIF) && have_itr_ctrl)
		notif_register_driver(&console_notif);

	return TEE_SUCCESS;
}
nex_driver_init(init_console_itr);

#ifdef CFG_NS_VIRTUALIZATION
static TEE_Result claim_console(void)
{
	uint32_t state = cpu_spin_lock_xsave(&console_notif_lock);

	console_notif_vm_id = virt_get_current_guest_id();
	if (!console_notif_backup_vm_id)
		console_notif_backup_vm_id = console_notif_vm_id;

	cpu_spin_unlock_xrestore(&console_notif_lock, state);

	return TEE_SUCCESS;
}
driver_init(claim_console);
#endif
#endif

/**
static void psc_send_mbox_msg(uint32_t arg0, uint32_t arg1, uint32_t arg2)
{
	struct io_pa_va base = { .pa = PSC_MBOX__MB2_BASE };

	base.va = io_pa_or_va_secure(&base, PSC_MBOX__MB2_SIZE);
	io_write32(base.va + PSC_MBOX__MB2_IN, arg0);
	io_write32(base.va + PSC_MBOX__MB2_IN + 4, arg1);
	io_write32(base.va + PSC_MBOX__MB2_IN + 8, arg2);
	dsb();
	io_write32(base.va + PSC_MBOX__MB2_EXT_CTRL, 1);
}

static int psc_recv_mbox_ack(psc_mailbox_message_t *msg)
{
	uint32_t valid = 0;
	uint32_t loop = 0;
	uint32_t timeout = PSC_MBOX_ACK_TIMEOUT;
	struct io_pa_va base = { .pa = PSC_MBOX__MB2_BASE };
	uint32_t data_idx = 0;

	if (!msg)
		return -1;

	base.va = io_pa_or_va_secure(&base, PSC_MBOX__MB2_SIZE);
	while (0x1U != valid && loop++ < timeout) {
		valid = io_read32(base.va + PSC_MBOX__MB2_PSC_CTRL) & 0x1U;
	}
	if (loop == PSC_MBOX_ACK_TIMEOUT)
		IMSG("PSC: mailbox ACK timeout");

	for (data_idx = 0; data_idx < MBOX_BUF_NWORDS; data_idx++)
		msg->data[data_idx] =
			io_read32(base.va + PSC_MBOX__MB2_OUT + 0x4U * data_idx);

	dsb();
	io_write32(base.va + PSC_MBOX__MB2_EXT_CTRL, 0x10);

	return loop >= PSC_MBOX_ACK_TIMEOUT ? -1 : 0;
}

TEE_Result tee_otp_get_hw_unique_key(struct tee_hw_unique_key *hwkey)
{
	psc_mailbox_message_t msg = { 0 };

	if (!hwkey)
		return TEE_ERROR_NO_DATA;

	psc_send_mbox_msg(PSC_MBOX_ATF_TEE_KDK_READ_CMD, 0, 0);
	if (psc_recv_mbox_ack(&msg)) {
		EMSG("TEE_KDK timeout");
		return TEE_ERROR_GENERIC;
	}

	memcpy(hwkey->data, &msg.data[1], sizeof(hwkey->data));
	memset(&msg, 0, sizeof(msg));

	return TEE_SUCCESS;
}
**/
