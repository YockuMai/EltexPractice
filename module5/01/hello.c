#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>

// SPDX-License-Identifier: LicenseRef-AnisimovNN

MODULE_LICENSE("AnisimovNN License");
MODULE_AUTHOR("AnisimovNN");
MODULE_DESCRIPTION("Hello World Module");

static int __init hello_init(void)
{
    printk(KERN_INFO "Hello world!\n");
    return 0;
}

static void __exit hello_cleanup(void)
{
    printk(KERN_INFO "Cleaning up module.\n");
}

module_init(hello_init);
module_exit(hello_cleanup);
