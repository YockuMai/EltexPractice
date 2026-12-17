#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/tty.h>
#include <linux/kd.h>
#include <linux/vt.h>
#include <linux/console_struct.h>
#include <linux/vt_kern.h>
#include <linux/timer.h>
#include <linux/version.h>

MODULE_DESCRIPTION("Модуль управления LED с помощью sys");
MODULE_LICENSE("GPL");
MODULE_AUTHOR("AnisimovNN");

#define BLINK_DELAY (HZ / 5)
#define ALL_LEDS_ON 0x07
#define RESTORE_LEDS 0xFF

static struct kobject *example_kobject;
static struct timer_list my_timer;
static struct tty_driver *my_driver;

static int _kbledstatus = 0;
static int test = 3; // По умолчанию 3 (011): горят 1-й и 2-й индикаторы

// Чтение текущего значения маски из /sys/kernel/systest/test
static ssize_t foo_show(struct kobject *kobj, struct kobj_attribute *attr,
                        char *buf)
{
        return sysfs_emit(buf, "%d\n", test);
}

// Запись новой маски (0..7) в /sys/kernel/systest/test
static ssize_t foo_store(struct kobject *kobj, struct kobj_attribute *attr,
                         const char *buf, size_t count)
{
        int val;
        int ret;

        ret = kstrtoint(buf, 10, &val);
        if (ret < 0) {
                pr_err("kbleds: ошибка парсинга числа: %d\n", ret);
                return ret;
        }

        if (val < 0 || val > ALL_LEDS_ON) {
                pr_err("kbleds: число вне диапазона 0..7: %d\n", val);
                return -EINVAL;
        }

        WRITE_ONCE(test, val);
        _kbledstatus = RESTORE_LEDS; // Сбрасываем текущее состояние, чтобы новый цикл начался сразу
        pr_info("kbleds: установлена новая маска = %d\n", val);

        return count;
}


static struct kobj_attribute foo_attribute = __ATTR(test, 0660, foo_show, foo_store);

// Обработчик таймера: переключает состояние светодиодов
static void my_timer_func(struct timer_list *ptr)
{
        int current_mask = READ_ONCE(test);
        struct tty_struct *tty = NULL;

        if (vc_cons[fg_console].d)
                tty = vc_cons[fg_console].d->port.tty;

        if (current_mask == 0 || _kbledstatus == current_mask)
                _kbledstatus = 0;
        else
                _kbledstatus = current_mask;

        if (tty && tty->driver && tty->driver->ops && tty->driver->ops->ioctl) {
                (tty->driver->ops->ioctl)(tty, KDSETLED, _kbledstatus);
        }

        mod_timer(&my_timer, jiffies + BLINK_DELAY);
}


static int __init kbleds_init(void)
{
        int error;

        pr_info("kbleds: загрузка модуля\n");

        if (!vc_cons[fg_console].d || !vc_cons[fg_console].d->port.tty) {
                pr_err("kbleds: активные tty не найдены\n");
                return -ENODEV;
        }

        my_driver = vc_cons[fg_console].d->port.tty->driver;

        // Создаем директорию /sys/kernel/systest
        example_kobject = kobject_create_and_add("systest", kernel_kobj);
        if (!example_kobject)
                return -ENOMEM;

        // Создаем файл /sys/kernel/systest/test
        error = sysfs_create_file(example_kobject, &foo_attribute.attr);
        if (error) {
                pr_err("kbleds: ошибка создания файла в /sys/kernel/systest\n");
                kobject_put(example_kobject);
                return error;
        }

        // Инициализируем и запускаем таймер
        timer_setup(&my_timer, my_timer_func, 0);
        mod_timer(&my_timer, jiffies + BLINK_DELAY);

        return 0;
}

static void __exit kbleds_cleanup(void)
{
        pr_info("kbleds: выгрузка модуля\n");

        // Останавливаем таймер синхронно
#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 2, 0)
        timer_delete_sync(&my_timer);
#else
        del_timer_sync(&my_timer);
#endif

        // Возвращаем светодиоды в штатный режим
        if (my_driver && my_driver->ops && my_driver->ops->ioctl) {
                (my_driver->ops->ioctl)(vc_cons[fg_console].d->port.tty,
                                        KDSETLED, RESTORE_LEDS);
        }

        // Удаляем объект sysfs
        kobject_put(example_kobject);
}

module_init(kbleds_init);
module_exit(kbleds_cleanup);

