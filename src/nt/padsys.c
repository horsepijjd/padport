/* padsys.c - PADPORT.SYS, kernel driver of PADPORT for Windows NT 3.1 - 4.0 (and later x86 NT):
 * reads console pads on the parallel port and the analog game port for PADPORT.DLL, and keeps
 * the state of program controlled joysticks ("api") for all processes.
 *
 * Settings: HKLM\System\CurrentControlSet\Services\PadPort\Parameters, values Joystick1 ..
 * Joystick16 (REG_SZ, "snes, lpt1, 10"). Only the I/O ports named there are accessed; they are
 * read at load time and on IOCTL_PADPORT_RELOAD. Requests are serialized with a mutex.
 */
#include "ntmin.h"
#include "../inc/padioctl.h"

unsigned nt_irq_off(void);
#pragma aux nt_irq_off = "pushfd" "pop eax" "cli" value [eax] modify exact [eax];
void nt_irq_on(unsigned f);
#pragma aux nt_irq_on = "test ah, 2" "jz short noint" "sti" "noint:" parm [eax] modify exact [];

#define PAD_IN(p)       READ_PORT_UCHAR((UCHAR *)(ULONG)(p))
#define PAD_OUT(p, v)   WRITE_PORT_UCHAR((UCHAR *)(ULONG)(p), (UCHAR)(v))
#define PAD_DELAY(us)   KeStallExecutionProcessor(us)
#define PAD_IRQ_OFF(f)  ((f) = nt_irq_off())
#define PAD_IRQ_ON(f)   nt_irq_on(f)
#include "../pad/pad.c"

static PADCFG g_cfg[PAD_MAXJOY];
static PADRAW g_feed[PAD_MAXJOY];
static KMUTEX g_lock;
static UNICODE_STRING g_devname, g_linkname;

static const WCHAR g_wdev[] = { '\\','D','e','v','i','c','e','\\','P','a','d','P','o','r','t',0 };
static const WCHAR g_wlink[] = { '\\','D','o','s','D','e','v','i','c','e','s','\\','P','A','D','P','O','R','T',0 };
static const WCHAR g_wparams[] = { 'P','a','d','P','o','r','t','\\','P','a','r','a','m','e','t','e','r','s',0 };

/* lpt1-3 on NT: the usual ISA addresses (the BIOS list is not reachable here) */
static unsigned short lpt_port(int n)
{
    static const unsigned short p[3] = { 0x378, 0x278, 0x3BC };
    return (n >= 1 && n <= 3) ? p[n - 1] : 0;
}

static void load_config(PADCFG *cfg)
{
    WCHAR wbuf[128];
    char abuf[128];
    WCHAR name[12];
    UNICODE_STRING us;
    RTL_QUERY_REGISTRY_TABLE t[2];
    int i, k;

    for (i = 0; i < PAD_MAXJOY; i++) {
        /* "Joystick" + number */
        static const char base[] = "Joystick";
        for (k = 0; base[k]; k++)
            name[k] = (WCHAR)base[k];
        if (i + 1 >= 10)
            name[k++] = (WCHAR)('0' + (i + 1) / 10);
        name[k++] = (WCHAR)('0' + (i + 1) % 10);
        name[k] = 0;
        us.Length = 0;
        us.MaximumLength = sizeof(wbuf) - sizeof(WCHAR);
        us.Buffer = wbuf;
        for (k = 0; k < (int)(sizeof(t) / sizeof(t[0])); k++) {
            int j;
            for (j = 0; j < (int)sizeof(t[0]); j++)
                ((unsigned char *)&t[k])[j] = 0;
        }
        t[0].Flags = RTL_QUERY_REGISTRY_DIRECT;
        t[0].Name = name;
        t[0].EntryContext = &us;
        t[0].DefaultType = REG_NONE;
        abuf[0] = 0;
        if (NT_SUCCESS(RtlQueryRegistryValues(RTL_REGISTRY_SERVICES, (PWSTR)g_wparams, t, 0, 0)) && us.Length) {
            int n = us.Length / 2;
            if (n > (int)sizeof(abuf) - 1)
                n = sizeof(abuf) - 1;
            for (k = 0; k < n; k++)
                abuf[k] = (char)(wbuf[k] < 0x80 ? wbuf[k] : '?');
            abuf[n] = 0;
        } else if (i < 2) {
            const char *d = i ? "snes, lpt1, 12" : "snes, lpt1, 10";
            for (k = 0; d[k]; k++)
                abuf[k] = d[k];
            abuf[k] = 0;
        }
        if (!abuf[0] || !pad_parse(&cfg[i], abuf))
            pad_parse(&cfg[i], "none");
        if (cfg[i].lpt)
            cfg[i].port = lpt_port(cfg[i].lpt);
    }
}

/* NT 3.1 checks mutex levels: a thread may only wait for a mutex whose level is above the
   level of the mutexes it holds (0 when it holds none), so level 0 can never be taken. The
   registry is read outside the lock, so its own mutexes are never taken while we hold ours. */
#define LOCK_LEVEL 1

static void lock(void)
{
    KeWaitForSingleObject(&g_lock, Executive, KernelMode, 0, 0);
}

static void unlock(void)
{
    KeReleaseMutex(&g_lock, 0);
}

static NTSTATUS NTAPI vj_create_close(DEVICE_OBJECT *dev, IRP *irp)
{
    (void)dev;
    irp->IoStatus.Status = STATUS_SUCCESS;
    irp->IoStatus.Information = 0;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}

static NTSTATUS NTAPI vj_ioctl(DEVICE_OBJECT *dev, IRP *irp)
{
    IO_STACK_LOCATION *sl = irp->CurrentStackLocation;
    PVOID buf = irp->SystemBuffer;
    ULONG in = sl->InputBufferLength, out = sl->OutputBufferLength, info = 0;
    NTSTATUS st = STATUS_SUCCESS;
    (void)dev;

    switch (sl->IoControlCode) {
    case IOCTL_PADPORT_READ: {
        ULONG id;
        PADRAWIO *v = (PADRAWIO *)buf;
        PADRAW r;
        PADCFG *c;
        if (in < sizeof(ULONG) || out < sizeof(PADRAWIO)) {
            st = STATUS_BUFFER_TOO_SMALL;
            break;
        }
        id = *(ULONG *)buf;
        if (id >= PAD_MAXJOY) {
            st = STATUS_INVALID_PARAMETER;
            break;
        }
        c = &g_cfg[id];
        lock();
        r.bits = 0;
        r.ax[0] = r.ax[1] = r.ax[2] = r.ax[3] = 0;
        r.flags = 0;
        r.id = 0;
        if (c->type == PT_API)
            r = g_feed[id];
        else if (c->type >= PT_GAMEPORT)
            pad_read(c, &r);
        v->type = c->type;
        v->port = c->port;
        unlock();
        v->bits = r.bits;
        v->ax[0] = r.ax[0];
        v->ax[1] = r.ax[1];
        v->ax[2] = r.ax[2];
        v->ax[3] = r.ax[3];
        v->flags = r.flags;
        v->id = r.id;
        v->pad[0] = v->pad[1] = 0;
        info = sizeof(PADRAWIO);
        break;
    }
    case IOCTL_PADPORT_FEED: {
        PADSET_FEED *f = (PADSET_FEED *)buf;
        PADRAW *r;
        if (in < sizeof(PADSET_FEED)) {
            st = STATUS_BUFFER_TOO_SMALL;
            break;
        }
        if (f->joystick >= PAD_MAXJOY || g_cfg[f->joystick].type != PT_API) {
            st = STATUS_INVALID_PARAMETER;
            break;
        }
        lock();
        r = &g_feed[f->joystick];
        r->ax[0] = f->x;
        r->ax[1] = f->y;
        r->ax[2] = f->z;
        r->ax[3] = f->r;
        r->bits = f->buttons;
        r->flags = PRF_PRESENT;
        unlock();
        break;
    }
    case IOCTL_PADPORT_RELOAD: {
        PADCFG cfg[PAD_MAXJOY];
        int i;
        load_config(cfg);
        lock();
        for (i = 0; i < PAD_MAXJOY; i++)
            g_cfg[i] = cfg[i];
        unlock();
        break;
    }
    case IOCTL_PADPORT_VERSION:
        if (out < sizeof(ULONG)) {
            st = STATUS_BUFFER_TOO_SMALL;
            break;
        }
        *(ULONG *)buf = PADPORT_VERSION;
        info = sizeof(ULONG);
        break;
    default:
        st = STATUS_INVALID_DEVICE_REQUEST;
        break;
    }
    irp->IoStatus.Status = st;
    irp->IoStatus.Information = info;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return st;
}

static void NTAPI vj_unload(DRIVER_OBJECT *drv)
{
    IoDeleteSymbolicLink(&g_linkname);
    if (drv->DeviceObject)
        IoDeleteDevice(drv->DeviceObject);
}

NTSTATUS NTAPI DriverEntry(DRIVER_OBJECT *drv, UNICODE_STRING *path)
{
    DEVICE_OBJECT *dev;
    NTSTATUS st;
    (void)path;

    RtlInitUnicodeString(&g_devname, g_wdev);
    RtlInitUnicodeString(&g_linkname, g_wlink);
    st = IoCreateDevice(drv, 0, &g_devname, FILE_DEVICE_UNKNOWN, 0, 0, &dev);
    if (!NT_SUCCESS(st))
        return st;
    dev->Flags |= DO_BUFFERED_IO;
    st = IoCreateSymbolicLink(&g_linkname, &g_devname);
    if (!NT_SUCCESS(st)) {
        IoDeleteDevice(dev);
        return st;
    }
    KeInitializeMutex(&g_lock, LOCK_LEVEL);
    load_config(g_cfg);
    drv->MajorFunction[IRP_MJ_CREATE] = vj_create_close;
    drv->MajorFunction[IRP_MJ_CLOSE] = vj_create_close;
    drv->MajorFunction[IRP_MJ_DEVICE_CONTROL] = vj_ioctl;
    drv->DriverUnload = vj_unload;
    return STATUS_SUCCESS;
}
