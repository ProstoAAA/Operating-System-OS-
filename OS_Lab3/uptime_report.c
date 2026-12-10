#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/timekeeping.h>

static struct proc_dir_entry *entry;

static int show(struct seq_file *file, void *data)
{
	seq_printf(file, "uptime_seconds: %lld\n",
		   (long long)ktime_get_boottime_seconds());
	return 0;
}

static int __init uptime_report_init(void)
{
	entry = proc_create_single("tsulab", 0444, NULL, show);
	if (!entry)
		return -ENOMEM;

	pr_info("Welcome to the Tomsk State University\n");
	return 0;
}

static void __exit uptime_report_exit(void)
{
	proc_remove(entry);
	pr_info("Tomsk State University forever!\n");
}

module_init(uptime_report_init);
module_exit(uptime_report_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Reports system uptime in /proc/tsulab");
