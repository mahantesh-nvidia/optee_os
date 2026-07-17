# SPDX-License-Identifier: BSD-2-Clause
#
# NVIDIA TH500 platform configuration.

PLATFORM_FLAVOR ?= th500

include core/arch/arm/cpu/cortex-armv8-0.mk
platform-debugger-arm := 1

$(call force,CFG_ARM64_core,y)
$(call force,CFG_USER_TA_TARGETS,ta_arm64)
$(call force,CFG_TEE_CORE_LOG_LEVEL,1)
$(call force,CFG_CORE_SEL2_SPMC,y)
$(call force,CFG_FFA_CONSOLE,n)
$(call force,CFG_CORE_PHYS_RELOCATABLE,y)
$(call force,CFG_LPAE_ADDR_SPACE_BITS,40)
$(call force,CFG_ARM_SMCCC_TRNG,y)
$(call force,CFG_WITH_SOFTWARE_PRNG,n)
$(call force,CFG_WITH_ARM_TRUSTED_FW,y)

ifeq ($(platform-debugger-arm),1)
# ARM debugger needs this
platform-cflags-debug-info = -gdwarf-2
platform-aflags-debug-info = -gdwarf-2
endif

$(call force,CFG_PL011,y)
$(call force,CFG_SECURE_TIME_SOURCE_CNTPCT,y)

ifneq ($(CFG_ARM64_core),y)
$(call force,CFG_ARM32_core,y)
endif

CFG_WITH_STATS ?= y
CFG_ENABLE_EMBEDDED_TESTS ?= y

ifeq ($(CFG_CORE_SEL2_SPMC),y)
$(call force,CFG_CORE_RESERVED_SHM,n)
$(call force,CFG_GIC,n)
else
$(call force,CFG_GIC,y)
endif

CFG_MULTI_CORE_HALTING ?= y
$(call force,CFG_TEE_CORE_NB_CORE,1)
$(call force,CFG_TZDRAM_START,0x97604000)
$(call force,CFG_TZDRAM_SIZE,0x01FFC000)
CFG_SHMEM_START  ?= 0x83000000
CFG_SHMEM_SIZE   ?= 0x00200000
$(call force,CFG_CORE_LARGE_PHYS_ADDR,y)
$(call force,CFG_CORE_ARM64_PA_BITS,40)
CFG_AUTO_MAX_PA_BITS ?= y
ifeq ($(CFG_CORE_SEL1_SPMC),y)
CFG_CORE_ASYNC_NOTIF_GIC_INTID ?= 9
endif

CFG_PKCS11_TA ?= y
CFG_PKCS11_TA_RSA_X_509 ?= y
