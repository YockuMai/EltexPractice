#include <linux/cdev.h> 
#include <linux/delay.h> 
#include <linux/device.h> 
#include <linux/fs.h> 
#include <linux/init.h> 
#include <linux/irq.h> 
#include <linux/kernel.h> 
#include <linux/module.h> 
#include <linux/poll.h> 
 
static int device_open(struct inode *, struct file *); 
static int device_release(struct inode *, struct file *); 
static ssize_t device_read(struct file *, char __user *, size_t, loff_t *); 
static ssize_t device_write(struct file *, const char __user *, size_t, loff_t *); 
 
#define SUCCESS 0 
#define DEVICE_NAME "CoolDevice" // Имя устройства
#define BUF_LEN 80 // Максимальная длина сообщения от устройства
 
static int major; // Старший номер устройства
enum { 
    CDEV_NOT_USED = 0, 
    CDEV_EXCLUSIVE_OPEN = 1, 
}; 
 
// Устройство открыто? Используется для предотвращения одновременного доступа к устройству
static atomic_t already_open = ATOMIC_INIT(CDEV_NOT_USED); 
static char msg[BUF_LEN]; // Сообщение устройства, которое будет передано, когда спросят
static struct class *cls; 
static struct file_operations chardev_fops = { 
    .owner = THIS_MODULE,
    .read = device_read, 
    .write = device_write, 
    .open = device_open, 
    .release = device_release
}; 
 
static int __init chardev_init(void)
{
    int ret;
    struct device *dev;

    major = register_chrdev(0, DEVICE_NAME, &chardev_fops);
    if (major < 0) {
        pr_alert("%s: Регистрация символьного устройства не удалась с ошибкой %d\n", DEVICE_NAME, major);
        return major;
    }
    pr_info("%s: Модуль включен. Получен старший номер устройства %d.\n", DEVICE_NAME, major);

    cls = class_create(DEVICE_NAME);
    if (IS_ERR(cls)) {
        ret = PTR_ERR(cls);
        pr_alert("%s: Не удалось создать класс устройства (ошибка %d)\n", DEVICE_NAME, ret);
        unregister_chrdev(major, DEVICE_NAME);
        return ret;
    }

    dev = device_create(cls, NULL, MKDEV(major, 0), NULL, DEVICE_NAME);
    if (IS_ERR(dev)) {
        ret = PTR_ERR(dev);
        pr_alert("%s: Не удалось создать устройство в /dev (ошибка %d)\n", DEVICE_NAME, ret);
        class_destroy(cls);
        unregister_chrdev(major, DEVICE_NAME);
        return ret;
    }

    pr_info("%s: Устройство создано в /dev/%s\n", DEVICE_NAME, DEVICE_NAME);
    return SUCCESS;
}

 
static void __exit chardev_exit(void){ 
    device_destroy(cls, MKDEV(major, 0)); 
    class_destroy(cls); 
 
    unregister_chrdev(major, DEVICE_NAME); 
    
    pr_info("%s: модуль выключен\n", DEVICE_NAME);
} 
 
// Методы
// Вызывается, когда процесс пытается открыть файл устройства
static int device_open(struct inode *inode, struct file *file)
{ 
    if (atomic_cmpxchg(&already_open, CDEV_NOT_USED, CDEV_EXCLUSIVE_OPEN)) 
        return -EBUSY; 
 
    pr_info("%s: файл устройства открыт\n", DEVICE_NAME);
    return SUCCESS; 
}

// Вызывается, когда процесс закрывает файл устройства
static int device_release(struct inode *inode, struct file *file)
{ 
    atomic_set(&already_open, CDEV_NOT_USED);
    pr_info("%s: файл устройства закрыт\n", DEVICE_NAME);
    return SUCCESS; 
}
 
 // Вызывается, когда процесс, который уже открыл файл устройства, пытается прочитать оттуда
static ssize_t device_read(struct file *filp, char __user *buffer,
                           size_t length, loff_t *offset)
{
    size_t msg_len = strlen(msg);
    size_t bytes_to_read;

    if (*offset < 0 || *offset >= msg_len)
        return 0;

    bytes_to_read = min(length, msg_len - (size_t)*offset);

    if (copy_to_user(buffer, msg + *offset, bytes_to_read) != 0)
        return -EFAULT;

    *offset += bytes_to_read;
    pr_info("%s: прочитано %zu байт\n", DEVICE_NAME, bytes_to_read);

    return bytes_to_read; 
}
  
// Вызывается, когда процесс пишет в файл устройства
static ssize_t device_write(struct file *filp, const char __user *buff, 
                            size_t len, loff_t *off)
{ 
    // Защита от переполнения
    if (len >= BUF_LEN) {
        pr_warn("%s: сообщение слишком длинное (макс %d байт)\n", DEVICE_NAME, BUF_LEN - 1);
        return -EINVAL;
    }

    memset(msg, 0, BUF_LEN);

    if (copy_from_user(msg, buff, len) != 0)
        return -EFAULT;

    msg[len] = '\0';
    pr_info("%s: записано %zu байт\n", DEVICE_NAME, len);

    return len; 
}

module_init(chardev_init); 
module_exit(chardev_exit); 
MODULE_LICENSE("GPL");
