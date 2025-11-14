#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/gpio/consumer.h>
#include <linux/device.h>
#include <linux/workqueue.h>
#include <linux/gpio/machine.h>   // lookup table support

#define DEVICE_NAME "simple_gpio_dev"

static int major;
static struct class *gpio_class;
static struct device *gpio_device;
static struct gpio_desc *gpio17;

static struct delayed_work gpio_work;

/*************** GPIO LOOKUP TABLE ****************/
static struct gpiod_lookup_table gpio_table = {
    .dev_id = DEVICE_NAME,
    .table = {
        //GPIO_LOOKUP("gpiochip0", 17, "led", GPIO_ACTIVE_HIGH),
        GPIO_LOOKUP("pinctrl-rp1", 17, "led", GPIO_ACTIVE_HIGH),
        { }
    },
};

/*************** GPIO REQUEST (RETRY UNTIL SUCCESS) ***************/
static void gpio_request_worker(struct work_struct *work)
{
    pr_info("simple_gpio: gpio_request_worker running\n");

    /* Install lookup table BEFORE calling gpiod_get() */
    gpiod_add_lookup_table(&gpio_table);

    gpio17 = gpiod_get(gpio_device, "led", GPIOD_OUT_LOW);
    if (IS_ERR(gpio17)) {
        pr_err("simple_gpio: gpiod_get failed, retrying in 300ms...\n");
        gpio17 = NULL;
        schedule_delayed_work(&gpio_work, msecs_to_jiffies(300));
        return;
    }

    pr_info("simple_gpio: GPIO17 successfully configured!\n");
}

/**************** FILE OPERATIONS ****************/
static ssize_t gpio_write(struct file *f,
                          const char __user *buf,
                          size_t len, loff_t *off)
{
    char c;

    if (!gpio17)
        return -ENODEV;

    if (copy_from_user(&c, buf, 1))
        return -EFAULT;

    gpiod_set_value(gpio17, (c == '1') ? 1 : 0);
    return len;
}

static ssize_t gpio_read(struct file *f,
                         char __user *buf,
                         size_t len, loff_t *off)
{
    char out[2];
    int v;

    if (!gpio17)
        return -ENODEV;

    if (*off != 0)
        return 0;

    v = gpiod_get_value(gpio17);
    out[0] = v ? '1' : '0';
    out[1] = '\n';

    if (copy_to_user(buf, out, 2))
        return -EFAULT;

    *off = 2;
    return 2;
}

static const struct file_operations fops = {
    .owner = THIS_MODULE,
    .write = gpio_write,
    .read  = gpio_read,
};

/**************** MODULE INIT ****************/
static int __init simple_gpio_init(void)
{
    pr_info("simple_gpio: init start\n");

    major = register_chrdev(0, DEVICE_NAME, &fops);

    gpio_class = class_create(DEVICE_NAME);

    gpio_device = device_create(
        gpio_class, NULL, MKDEV(major, 0), NULL, DEVICE_NAME);

    /* schedule GPIO request (with retries) */
    INIT_DELAYED_WORK(&gpio_work, gpio_request_worker);
    schedule_delayed_work(&gpio_work, 0);

    pr_info("simple_gpio: init end\n");
    return 0;
}

/**************** MODULE EXIT ****************/
static void __exit simple_gpio_exit(void)
{
    cancel_delayed_work_sync(&gpio_work);

    if (gpio17) {
        gpiod_set_value(gpio17, 0);
        gpiod_put(gpio17);
    }

    gpiod_remove_lookup_table(&gpio_table);

    device_destroy(gpio_class, MKDEV(major, 0));
    class_destroy(gpio_class);
    unregister_chrdev(major, DEVICE_NAME);

    pr_info("simple_gpio: exit\n");
}

module_init(simple_gpio_init);
module_exit(simple_gpio_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Vineesh");
MODULE_DESCRIPTION("RPi5 GPIO17 Character Driver - Final Working Version");

