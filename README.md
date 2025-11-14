# linuxgpiodriver
linux gpio driver for raspberry pi

to insert driver
sudo insmod simple_gpio_driver.ko

to remove driver
sudo rmmod simple_gpio_driver.ko

pin low

echo 0 | sudo tee /dev/simple_gpio_dev

pin high

echo 1 | sudo tee /dev/simple_gpio_dev

to see values

sudo cat /dev/simple_gpio_dev

to see kernel logs

dmesg | tail -50





