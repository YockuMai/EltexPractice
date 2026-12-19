#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/netlink.h>
#include <linux/skbuff.h>
#include <net/sock.h>

// Номер пользовательского протокола (должен быть < MAX_LINKS, обычно 32; 31 обычно свободен)
#define NETLINK_USER 31
#define MODULE_NAME "netlink"

static struct sock *nl_sk = NULL;

// Функция обратного вызова, срабатывающая при получении сообщения от userspace
static void nl_recv_msg(struct sk_buff *skb)
{
    struct nlmsghdr *nlh;
    struct sk_buff *skb_out;
    int pid;
    int msg_size;
    int res;
    char *msg = "Привет из пространства ядра!";

    pr_info("%s: входящее сообщение\n", MODULE_NAME);

    msg_size = strlen(msg) + 1; // +1 для завершающего нуль-байта '\0'

    // Извлекаем заголовок Netlink из буфера пакета (sk_buff)
    nlh = (struct nlmsghdr *)skb->data;
    pr_info("%s: получено от userspace: %s\n", MODULE_NAME, (char *)nlmsg_data(nlh));

    // Запоминаем PID процесса-отправителя, чтобы знать, кому отвечать
    pid = nlh->nlmsg_pid;

    // Выделяем новый буфер sk_buff для ответного сообщения
    skb_out = nlmsg_new(msg_size, GFP_KERNEL);
    if (!skb_out) {
        pr_err("%s: ошибка выделения памяти под skb\n", MODULE_NAME);
        return;
    }

    // Заполняем заголовок Netlink в новом буфере
    nlh = nlmsg_put(skb_out, 0, 0, NLMSG_DONE, msg_size, 0);
    NETLINK_CB(skb_out).dst_group = 0; /* Отправка конкретному процессу (unicast), не в группу */

    // Копируем полезную нагрузку (наш ответ) в пакет
    memcpy(nlmsg_data(nlh), msg, msg_size);

    // Отправляем сообщение обратно процессу с указанным PID
    res = nlmsg_unicast(nl_sk, skb_out, pid);
    if (res < 0)
        pr_err("%s: ошибка отправки ответа в userspace (%d)\n", MODULE_NAME, res);
}

static int __init nl_module_init(void)
{
    // Настройка конфигурации сокета
    struct netlink_kernel_cfg cfg = {
        .input = nl_recv_msg, // Указываем обработчик входящих сообщений
    };

    pr_info("%s: инициализация модуля\n", MODULE_NAME);

    // Создаем Netlink-сокет в основном сетевом пространстве имен (&init_net)
    nl_sk = netlink_kernel_create(&init_net, NETLINK_USER, &cfg);
    if (!nl_sk) {
        pr_alert("%s: не удалось создать netlink-сокет\n", MODULE_NAME);
        return -ENOMEM;
    }

    return 0;
}

static void __exit nl_module_exit(void)
{
    pr_info("%s: выгрузка модуля\n", MODULE_NAME);
    // Освобождаем сокет при выгрузке модуля
    netlink_kernel_release(nl_sk);
}

module_init(nl_module_init);
module_exit(nl_module_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("AnisimovNN");

