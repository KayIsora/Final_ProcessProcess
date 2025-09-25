// kernel/my_driver.c
// Minimal procfs-based monitoring driver (GPL-2.0)
// Compatible with Linux 5.x/6.x typical headers

#include <linux/init.h>
#include <linux/module.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/jiffies.h>
#include <linux/uaccess.h>
#include <linux/spinlock.h>
#include <linux/workqueue.h>
#include <linux/random.h>
#include <linux/ktime.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Process Monitor");
MODULE_DESCRIPTION("Simple monitoring driver exposing /proc/pm/*");
MODULE_VERSION("1.0");

#define PM_ROOT          "pm"
#define CAT_CPU          "cpu"
#define CAT_MEM          "mem"
#define CAT_NET          "net"

struct pm_node {
	const char *name;               // "cpu" | "mem" | "net"
	struct proc_dir_entry *dir;     // /proc/pm/<name>
	struct proc_dir_entry *p_config;
	struct proc_dir_entry *p_status;
	struct proc_dir_entry *p_data;

	/* state */
	spinlock_t lock;
	bool enabled;
	u32 interval_ms;                // update cadence requested by userspace
	/* latest snapshot */
	u64 ts_ns;
	u32 v1, v2;                     // value pair per category (usage %, KB, kpps...)
	/* worker */
	struct delayed_work dwork;
};

static struct proc_dir_entry *pm_root;
static struct pm_node g_cpu, g_mem, g_net;
static struct workqueue_struct *pm_wq;

static void pm_update_random(struct pm_node *n)
{
	u32 a = 0, b = 0;

	if (n == &g_cpu) {        // usage %
		get_random_bytes(&a, sizeof(a));
		a = (a % 100);
		b = 0;
	} else if (n == &g_mem) { // used/total MB (toy)
		get_random_bytes(&a, sizeof(a));
		get_random_bytes(&b, sizeof(b));
		a = 256 + (a % 4096);
		b = a + (b % 2048);
	} else {                  // net: tx/rx kBps (toy)
		get_random_bytes(&a, sizeof(a));
		get_random_bytes(&b, sizeof(b));
		a = a % 10000;
		b = b % 10000;
	}
	n->ts_ns = ktime_get_ns();
	n->v1 = a;
	n->v2 = b;
}

static void pm_worker(struct work_struct *ws)
{
	struct pm_node *n = container_of(to_delayed_work(ws), struct pm_node, dwork);
	unsigned long flags;

	spin_lock_irqsave(&n->lock, flags);
	if (n->enabled) {
		pm_update_random(n);
		queue_delayed_work(pm_wq, &n->dwork,
		                   msecs_to_jiffies(n->interval_ms ?: 200));
	}
	spin_unlock_irqrestore(&n->lock, flags);
}

/* ---------- procfs read helpers ---------- */

static int pm_status_show(struct seq_file *m, void *v)
{
	struct pm_node *n = m->private;
	unsigned long flags;
	bool en;
	u32 itv;

	spin_lock_irqsave(&n->lock, flags);
	en = n->enabled;
	itv = n->interval_ms;
	spin_unlock_irqrestore(&n->lock, flags);

	seq_printf(m, "enabled=%d interval_ms=%u\n", en ? 1 : 0, itv);
	return 0;
}

static int pm_data_show(struct seq_file *m, void *v)
{
	struct pm_node *n = m->private;
	unsigned long flags;
	u64 ts;
	u32 v1, v2;

	spin_lock_irqsave(&n->lock, flags);
	ts = n->ts_ns; v1 = n->v1; v2 = n->v2;
	spin_unlock_irqrestore(&n->lock, flags);

	if (n == &g_cpu) {
		seq_printf(m, "cpu.usage=%u ts=%llu\n",
		           v1, (unsigned long long)ts);
	} else if (n == &g_mem) {
		seq_printf(m, "mem.used_mb=%u mem.total_mb=%u ts=%llu\n",
		           v1, v2, (unsigned long long)ts);
	} else {
		seq_printf(m, "net.tx_kbps=%u net.rx_kbps=%u ts=%llu\n",
		           v1, v2, (unsigned long long)ts);
	}
	return 0;
}

static int pm_open_status(struct inode *inode, struct file *file)
{
	return single_open(file, pm_status_show, pde_data(inode));
}

static int pm_open_data(struct inode *inode, struct file *file)
{
	return single_open(file, pm_data_show, pde_data(inode));
}

static const struct proc_ops pm_status_fops = {
	.proc_open    = pm_open_status,
	.proc_read    = seq_read,
	.proc_lseek   = seq_lseek,
	.proc_release = single_release,
};

static const struct proc_ops pm_data_fops = {
	.proc_open    = pm_open_data,
	.proc_read    = seq_read,
	.proc_lseek   = seq_lseek,
	.proc_release = single_release,
};

/* config: "1 [interval_ms]" or "0" */
static ssize_t pm_write_config(struct file *file, const char __user *ubuf,
                               size_t len, loff_t *ppos)
{
	struct pm_node *n = pde_data(file_inode(file));
	char buf[64];
	unsigned long flags;
	bool want_enable = false;
	unsigned int itv = 200;

	if (len >= sizeof(buf))
		len = sizeof(buf) - 1;
	if (copy_from_user(buf, ubuf, len))
		return -EFAULT;
	buf[len] = '\0';

	if (buf[0] == '1') {
		want_enable = true;
		if (sscanf(buf, "1 %u", &itv) != 2)
			itv = 200;
	} else {
		want_enable = false;
	}

	spin_lock_irqsave(&n->lock, flags);
	n->interval_ms = itv;
	if (want_enable && !n->enabled) {
		n->enabled = true;
		pm_update_random(n);
		queue_delayed_work(pm_wq, &n->dwork,
		                   msecs_to_jiffies(n->interval_ms));
	} else if (!want_enable && n->enabled) {
		n->enabled = false;
		cancel_delayed_work_sync(&n->dwork);
	}
	spin_unlock_irqrestore(&n->lock, flags);

	*ppos += len;
	return len;
}

static const struct proc_ops pm_config_fops = {
	.proc_write = pm_write_config,
	.proc_lseek = noop_llseek,
};

/* ---------- init helpers ---------- */

static int pm_node_create(struct pm_node *n, const char *name)
{
	n->name = name;
	spin_lock_init(&n->lock);
	n->enabled = false;
	n->interval_ms = 200;
	n->ts_ns = 0;
	n->v1 = n->v2 = 0;

	n->dir = proc_mkdir(name, pm_root);
	if (!n->dir) return -ENOMEM;

	n->p_config = proc_create_data("config", 0222, n->dir,
	                               &pm_config_fops, n);
	n->p_status = proc_create_data("status", 0444, n->dir,
	                               &pm_status_fops, n);
	n->p_data   = proc_create_data("data",   0444, n->dir,
	                               &pm_data_fops,   n);

	if (!n->p_config || !n->p_status || !n->p_data)
		return -ENOMEM;

	INIT_DELAYED_WORK(&n->dwork, pm_worker);
	return 0;
}

static void pm_node_destroy(struct pm_node *n)
{
	if (n->enabled) {
		cancel_delayed_work_sync(&n->dwork);
		n->enabled = false;
	}
	if (n->p_data)   remove_proc_entry("data", n->dir);
	if (n->p_status) remove_proc_entry("status", n->dir);
	if (n->p_config) remove_proc_entry("config", n->dir);
	if (n->dir)      remove_proc_subtree(n->name, pm_root);
}

static int __init pm_init(void)
{
	int ret;

	pm_wq = alloc_ordered_workqueue("pm_wq", 0);
	if (!pm_wq) return -ENOMEM;

	pm_root = proc_mkdir(PM_ROOT, NULL);
	if (!pm_root) {
		destroy_workqueue(pm_wq);
		return -ENOMEM;
	}

	if ((ret = pm_node_create(&g_cpu, CAT_CPU)) ||
	    (ret = pm_node_create(&g_mem, CAT_MEM)) ||
	    (ret = pm_node_create(&g_net, CAT_NET))) {
		pr_err("pm: failed to create nodes (%d)\n", ret);
		pm_node_destroy(&g_cpu);
		pm_node_destroy(&g_mem);
		pm_node_destroy(&g_net);
		remove_proc_subtree(PM_ROOT, NULL);
		destroy_workqueue(pm_wq);
		return ret ?: -ENOMEM;
	}

	pr_info("pm: /proc/%s/* ready\n", PM_ROOT);
	return 0;
}

static void __exit pm_exit(void)
{
	pm_node_destroy(&g_cpu);
	pm_node_destroy(&g_mem);
	pm_node_destroy(&g_net);
	if (pm_root) remove_proc_subtree(PM_ROOT, NULL);
	if (pm_wq) destroy_workqueue(pm_wq);
	pr_info("pm: unloaded\n");
}

module_init(pm_init);
module_exit(pm_exit);
