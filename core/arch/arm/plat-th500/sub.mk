global-incdirs-y += .
srcs-y += main.c
srcs-$(CFG_WITH_USER_TA) += vendor_props.c
#arm64-platform-cppflags += -DHW_UNIQUE_KEY_LENGTH=32
