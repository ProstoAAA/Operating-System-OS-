#include <linux/module.h>
#include <linux/blkdev.h>
#include <linux/blk-mq.h>
#include <linux/highmem.h>
#include <linux/version.h>

#define DEVICE_NAME "zero_block"
#define DISK_SECTORS 32768

static int major;
static struct gendisk *zero_disk;
static struct blk_mq_tag_set tag_set;

static blk_status_t zero_queue_rq(struct blk_mq_hw_ctx *hctx,
                                 const struct blk_mq_queue_data *bd)
{
    struct request *req = bd->rq;
    struct req_iterator iter;
    struct bio_vec bvec;
    blk_status_t status = BLK_STS_OK;
    void *buffer;

    blk_mq_start_request(req);

    if (req_op(req) != REQ_OP_READ) {
        status = BLK_STS_NOTSUPP;
    } else {
        rq_for_each_segment(bvec, req, iter) {
            buffer = kmap_local_page(bvec.bv_page);
            memset((char *)buffer + bvec.bv_offset, 0, bvec.bv_len);
            kunmap_local(buffer);
            flush_dcache_page(bvec.bv_page);
        }
    }

    blk_mq_end_request(req, status);
    return BLK_STS_OK;
}

static const struct blk_mq_ops zero_mq_ops = {
    .queue_rq = zero_queue_rq,
};

static const struct block_device_operations zero_fops = {
    .owner = THIS_MODULE,
};

static int __init zero_init(void)
{
    int ret;

    major = register_blkdev(0, DEVICE_NAME);
    if (major < 0)
        return major;

    tag_set.ops = &zero_mq_ops;
    tag_set.nr_hw_queues = 1;
    tag_set.queue_depth = 32;
    tag_set.numa_node = NUMA_NO_NODE;
    tag_set.flags = BLK_MQ_F_SHOULD_MERGE;

    ret = blk_mq_alloc_tag_set(&tag_set);
    if (ret)
        goto unregister_device;

#if LINUX_VERSION_CODE >= KERNEL_VERSION(6, 9, 0)
    zero_disk = blk_mq_alloc_disk(&tag_set, NULL, NULL);
#else
    zero_disk = blk_mq_alloc_disk(&tag_set, NULL);
#endif
    if (IS_ERR(zero_disk)) {
        ret = PTR_ERR(zero_disk);
        goto free_tags;
    }

    zero_disk->major = major;
    zero_disk->first_minor = 0;
    zero_disk->minors = 1;
    zero_disk->fops = &zero_fops;
    zero_disk->flags |= GENHD_FL_NO_PART;
    strscpy(zero_disk->disk_name, DEVICE_NAME, DISK_NAME_LEN);

    set_capacity(zero_disk, DISK_SECTORS);
    set_disk_ro(zero_disk, true);

    ret = add_disk(zero_disk);
    if (ret)
        goto free_disk;

    pr_info("zero_block: device registered, major=%d, size=%d bytes\n",
            major, DISK_SECTORS * SECTOR_SIZE);
    return 0;

free_disk:
    put_disk(zero_disk);
free_tags:
    blk_mq_free_tag_set(&tag_set);
unregister_device:
    unregister_blkdev(major, DEVICE_NAME);
    return ret;
}

static void __exit zero_exit(void)
{
    del_gendisk(zero_disk);
    put_disk(zero_disk);
    blk_mq_free_tag_set(&tag_set);
    unregister_blkdev(major, DEVICE_NAME);
    pr_info("zero_block: device removed\n");
}

module_init(zero_init);
module_exit(zero_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Read-only zero-filled block device");
