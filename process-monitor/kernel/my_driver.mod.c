#include <linux/module.h>
#include <linux/export-internal.h>
#include <linux/compiler.h>

MODULE_INFO(name, KBUILD_MODNAME);

__visible struct module __this_module
__section(".gnu.linkonce.this_module") = {
	.name = KBUILD_MODNAME,
	.init = init_module,
#ifdef CONFIG_MODULE_UNLOAD
	.exit = cleanup_module,
#endif
	.arch = MODULE_ARCH_INIT,
};



static const struct modversion_info ____versions[]
__used __section("__versions") = {
	{ 0x81a1a811, "_raw_spin_unlock_irqrestore" },
	{ 0x12cfb334, "seq_printf" },
	{ 0x534ed5f3, "__msecs_to_jiffies" },
	{ 0x8ce83585, "queue_delayed_work_on" },
	{ 0xe4de56b4, "__ubsan_handle_load_invalid_value" },
	{ 0xa61fd7aa, "__check_object_size" },
	{ 0x092a35a2, "_copy_from_user" },
	{ 0x173ec8da, "sscanf" },
	{ 0x85acaba2, "cancel_delayed_work_sync" },
	{ 0x90a48d82, "__ubsan_handle_out_of_bounds" },
	{ 0xfefac423, "remove_proc_entry" },
	{ 0x1f678830, "remove_proc_subtree" },
	{ 0xdf4bee3d, "alloc_workqueue" },
	{ 0xe8213e80, "_printk" },
	{ 0xbeb1d261, "destroy_workqueue" },
	{ 0x1d177ede, "noop_llseek" },
	{ 0xd22cd56f, "seq_read" },
	{ 0x388dee05, "seq_lseek" },
	{ 0xae030cd0, "single_release" },
	{ 0xd272d446, "__fentry__" },
	{ 0xda212183, "proc_mkdir" },
	{ 0xf4d25b68, "proc_create_data" },
	{ 0x71798f7e, "delayed_work_timer_fn" },
	{ 0x02f9bbf0, "init_timer_key" },
	{ 0xd272d446, "__x86_return_thunk" },
	{ 0x224a53e7, "get_random_bytes" },
	{ 0x97acb853, "ktime_get" },
	{ 0xd272d446, "__stack_chk_fail" },
	{ 0x5218fe90, "single_open" },
	{ 0xe1e1f979, "_raw_spin_lock_irqsave" },
	{ 0x70eca2ca, "module_layout" },
};

static const u32 ____version_ext_crcs[]
__used __section("__version_ext_crcs") = {
	0x81a1a811,
	0x12cfb334,
	0x534ed5f3,
	0x8ce83585,
	0xe4de56b4,
	0xa61fd7aa,
	0x092a35a2,
	0x173ec8da,
	0x85acaba2,
	0x90a48d82,
	0xfefac423,
	0x1f678830,
	0xdf4bee3d,
	0xe8213e80,
	0xbeb1d261,
	0x1d177ede,
	0xd22cd56f,
	0x388dee05,
	0xae030cd0,
	0xd272d446,
	0xda212183,
	0xf4d25b68,
	0x71798f7e,
	0x02f9bbf0,
	0xd272d446,
	0x224a53e7,
	0x97acb853,
	0xd272d446,
	0x5218fe90,
	0xe1e1f979,
	0x70eca2ca,
};
static const char ____version_ext_names[]
__used __section("__version_ext_names") =
	"_raw_spin_unlock_irqrestore\0"
	"seq_printf\0"
	"__msecs_to_jiffies\0"
	"queue_delayed_work_on\0"
	"__ubsan_handle_load_invalid_value\0"
	"__check_object_size\0"
	"_copy_from_user\0"
	"sscanf\0"
	"cancel_delayed_work_sync\0"
	"__ubsan_handle_out_of_bounds\0"
	"remove_proc_entry\0"
	"remove_proc_subtree\0"
	"alloc_workqueue\0"
	"_printk\0"
	"destroy_workqueue\0"
	"noop_llseek\0"
	"seq_read\0"
	"seq_lseek\0"
	"single_release\0"
	"__fentry__\0"
	"proc_mkdir\0"
	"proc_create_data\0"
	"delayed_work_timer_fn\0"
	"init_timer_key\0"
	"__x86_return_thunk\0"
	"get_random_bytes\0"
	"ktime_get\0"
	"__stack_chk_fail\0"
	"single_open\0"
	"_raw_spin_lock_irqsave\0"
	"module_layout\0"
;

MODULE_INFO(depends, "");


MODULE_INFO(srcversion, "0551EA932A35CF9885A97D2");
