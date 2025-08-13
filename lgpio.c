#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/platform_device.h>
#include <linux/gpio/consumer.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/timer.h>
#include <linux/jiffies.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/of_device.h>
#include <linux/of.h>

struct lgpio_data {
    struct gpio_desc *led;
    struct timer_list blink_timer;
    unsigned int interval; // seconds
    bool led_state;
    struct mutex lock;
};

static struct lgpio_data *lgpio;
static struct kobject *lgpio_kobj;

static void blink_timer_fn(struct timer_list *t)
{
    struct lgpio_data *data = container_of(t, struct lgpio_data, blink_timer);

    mutex_lock(&data->lock);
    data->led_state = !data->led_state;
    gpiod_set_value(data->led, data->led_state);

    if (data->interval > 0)
        mod_timer(&data->blink_timer, jiffies + msecs_to_jiffies(data->interval * HZ));

    mutex_unlock(&data->lock);
}

static ssize_t led_on_store(struct kobject *kobj, struct kobj_attribute *attr,
                            const char *buf, size_t count)
{
    mutex_lock(&lgpio->lock);
    lgpio->interval = 0;
    gpiod_set_value(lgpio->led, 1);
    lgpio->led_state = true;
    timer_delete_sync(&lgpio->blink_timer);
    mutex_unlock(&lgpio->lock);
    return count;
}
static struct kobj_attribute led_on_attr = __ATTR(on, 0220, NULL, led_on_store);

static ssize_t led_off_store(struct kobject *kobj, struct kobj_attribute *attr,
                             const char *buf, size_t count)
{
    mutex_lock(&lgpio->lock);
    lgpio->interval = 0;
    gpiod_set_value(lgpio->led, 0);
    lgpio->led_state = false;
    timer_delete_sync(&lgpio->blink_timer);
    mutex_unlock(&lgpio->lock);
    return count;
}
static struct kobj_attribute led_off_attr = __ATTR(off, 0220, NULL, led_off_store);

static ssize_t interval_store(struct kobject *kobj, struct kobj_attribute *attr,
                              const char *buf, size_t count)
{
    unsigned int val;
    if (kstrtouint(buf, 10, &val))
        return -EINVAL;

    mutex_lock(&lgpio->lock);
    lgpio->interval = val;

    timer_delete_sync(&lgpio->blink_timer);

    if (val > 0)
        mod_timer(&lgpio->blink_timer, jiffies + msecs_to_jiffies(lgpio->interval * HZ));
    else {
        gpiod_set_value(lgpio->led, 1);
        lgpio->led_state = true;
    }

    mutex_unlock(&lgpio->lock);
    return count;
}
static struct kobj_attribute interval_attr = __ATTR(interval, 0220, NULL, interval_store);

static struct attribute *lgpio_attrs[] = {
    &led_on_attr.attr,
    &led_off_attr.attr,
    &interval_attr.attr,
    NULL,
};

static struct attribute_group lgpio_group = {
    .attrs = lgpio_attrs,
};

static int lgpio_probe(struct platform_device *pdev)
{
    lgpio = devm_kzalloc(&pdev->dev, sizeof(*lgpio), GFP_KERNEL);
    if (!lgpio)
        return -ENOMEM;

    mutex_init(&lgpio->lock);

    lgpio->led = gpiod_get(&pdev->dev, "led-gp", GPIOD_OUT_LOW);
    if (IS_ERR(lgpio->led)) {
        pr_err("Failed to get LED GPIO: %ld\n", PTR_ERR(lgpio->led));
        return PTR_ERR(lgpio->led);
    }
    pr_info("Device tree request success");

    timer_setup(&lgpio->blink_timer, blink_timer_fn, 0);
    pr_info("Timer setup success");

    lgpio_kobj = kobject_create_and_add("lgpio_led", kernel_kobj);
    if (!lgpio_kobj) {
        gpiod_put(lgpio->led);
        return -ENOMEM;
    }
    pr_info("Sysfs entries success");

    if (sysfs_create_group(lgpio_kobj, &lgpio_group)) {
        kobject_put(lgpio_kobj);
        gpiod_put(lgpio->led);
        return -ENOMEM;
    }

    pr_info("lgpio LED driver initialized\n");
    return 0;
}

static void lgpio_remove(struct platform_device *pdev)
{
    timer_delete_sync(&lgpio->blink_timer);
    gpiod_set_value(lgpio->led, 0);
    gpiod_put(lgpio->led);
    kobject_put(lgpio_kobj);
    pr_info("lgpio LED driver removed\n");
}

static const struct of_device_id lgpio_of_match[] = {
    { .compatible = "lgpio_vendor,lgpio" },
    {},
};
MODULE_DEVICE_TABLE(of, lgpio_of_match);

static struct platform_driver lgpio_driver = {
    .driver = {
        .name = "lgpio_led",           // can stay the same
        .owner = THIS_MODULE,
        .of_match_table = lgpio_of_match,
    },
    .probe = lgpio_probe,
    .remove = lgpio_remove,
};

static int __init lgpio_init(void)
{
    return platform_driver_register(&lgpio_driver);
}

static void __exit lgpio_exit(void)
{
    platform_driver_unregister(&lgpio_driver);
}

module_init(lgpio_init);
module_exit(lgpio_exit);

MODULE_LICENSE("GPL");
