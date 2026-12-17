#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
 
#define N 10

static size_t len, temp;
static char *msg;
static struct proc_dir_entry *my_entry;
 
static ssize_t read_proc(struct file *filp, char *buf, size_t count, loff_t *offp ) {
    size_t offset = len - temp;
    
    if(count > temp)
        count = temp;

    if(count == 0) {
        temp = len;
        return 0;
    }
    
    if (copy_to_user(buf, msg + offset, count))
        return -EFAULT;
    
    temp -= count;
    return count;
}
 
static ssize_t write_proc(struct file *filp, const char *buf, size_t count, loff_t *offp) {
    if (count > N) 
        count = N;

    if (copy_from_user(msg, buf, count))
        return -EFAULT;

    len = count;
    temp = len;
    return count;
}
 
static const struct proc_ops proc_fops = {
    .proc_read = read_proc,
    .proc_write = write_proc,
};
 
static int __init proc_init (void) {
    msg = kmalloc(N * sizeof(char), GFP_KERNEL);
    if (!msg){
        pr_err("Не удалось выделить память под сообщение\n");
        return -ENOMEM;
    }
    
    my_entry = proc_create("procModule", 0666, NULL, &proc_fops);
    if (!my_entry) {
        pr_err("Не удалось создать запись в /proc\n");
        kfree(msg);
        return -ENOMEM;
    }

    pr_info("Модуль загружен\n");
    return 0;
}
 
static void __exit proc_cleanup(void) {
    proc_remove(my_entry);
    kfree(msg);
    pr_info("Модуль выгружен, ресурсы освобождены\n");
}
 
MODULE_LICENSE("GPL");
MODULE_AUTHOR("AnisimovNN");
module_init(proc_init);
module_exit(proc_cleanup);
