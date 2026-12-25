/* ntmin.h - the part of the Windows NT kernel interface PADPORT.SYS uses, with the structure
 * layouts of Windows NT 3.1 (unchanged up to NT 4.0 and later for these fields; checked against
 * the NT 3.1 DDK NTDDK.H). Only functions that NT 3.1 exports are declared. */
#ifndef NTMIN_H
#define NTMIN_H

#define NTAPI __stdcall

typedef unsigned char UCHAR, BOOLEAN;
typedef char CCHAR;
typedef short CSHORT;
typedef unsigned short USHORT, WCHAR;
typedef long LONG, NTSTATUS;
typedef unsigned long ULONG;
typedef void *PVOID;
typedef WCHAR *PWSTR;

#define STATUS_SUCCESS                0x00000000L
#define STATUS_INVALID_PARAMETER      0xC000000DL
#define STATUS_INVALID_DEVICE_REQUEST 0xC0000010L
#define STATUS_BUFFER_TOO_SMALL       0xC0000023L
#define STATUS_INSUFFICIENT_RESOURCES 0xC000009AL
#define NT_SUCCESS(s) ((NTSTATUS)(s) >= 0)

typedef struct {
    USHORT Length, MaximumLength;
    PWSTR Buffer;
} UNICODE_STRING;

typedef struct {
    NTSTATUS Status;
    ULONG Information;
} IO_STATUS_BLOCK;

/* IO_STACK_LOCATION: MajorFunction at 0, Parameters at 4 */
typedef struct {
    UCHAR MajorFunction, MinorFunction, Flags, Control;
    ULONG OutputBufferLength;      /* Parameters.DeviceIoControl */
    ULONG InputBufferLength;
    ULONG IoControlCode;
    PVOID Type3InputBuffer;
} IO_STACK_LOCATION;

/* IRP: AssociatedIrp.SystemBuffer at 0Ch, IoStatus at 18h, Tail.Overlay.CurrentStackLocation at 60h */
typedef struct {
    CSHORT Type;
    USHORT Size;
    PVOID MdlAddress;
    ULONG Flags;
    PVOID SystemBuffer;
    PVOID ThreadListEntry[2];
    IO_STATUS_BLOCK IoStatus;
    UCHAR misc[0x60 - 0x20];
    IO_STACK_LOCATION *CurrentStackLocation;
} IRP;

struct _DEVICE_OBJECT;
typedef NTSTATUS (NTAPI *DRIVER_DISPATCH)(struct _DEVICE_OBJECT *, IRP *);

/* DRIVER_OBJECT: DriverUnload at 34h, MajorFunction at 38h */
typedef struct _DRIVER_OBJECT {
    CSHORT Type, Size;
    struct _DEVICE_OBJECT *DeviceObject;
    ULONG Flags;
    PVOID DriverStart;
    ULONG DriverSize;
    PVOID DriverSection;
    ULONG Count;                    /* NT 4.0: DriverExtension */
    UNICODE_STRING DriverName;
    PVOID HardwareDatabase;
    PVOID FastIoDispatch;
    PVOID DriverInit;
    PVOID DriverStartIo;
    void (NTAPI *DriverUnload)(struct _DRIVER_OBJECT *);
    DRIVER_DISPATCH MajorFunction[28];
} DRIVER_OBJECT;

/* DEVICE_OBJECT: Flags at 1Ch, DeviceExtension at 28h */
typedef struct _DEVICE_OBJECT {
    CSHORT Type;
    USHORT Size;
    LONG ReferenceCount;
    DRIVER_OBJECT *DriverObject;
    struct _DEVICE_OBJECT *NextDevice, *AttachedDevice;
    IRP *CurrentIrp;
    PVOID Timer;
    ULONG Flags;
    ULONG Characteristics;
    PVOID Vpb;
    PVOID DeviceExtension;
} DEVICE_OBJECT;

#define IRP_MJ_CREATE          0x00
#define IRP_MJ_CLOSE           0x02
#define IRP_MJ_DEVICE_CONTROL  0x0E
#define IRP_MJ_MAXIMUM         0x1B
#define FILE_DEVICE_UNKNOWN    0x22
#define DO_BUFFERED_IO         0x04
#define IO_NO_INCREMENT        0

/* registry query */
typedef struct {
    PVOID QueryRoutine;
    ULONG Flags;
    PWSTR Name;
    PVOID EntryContext;
    ULONG DefaultType;
    PVOID DefaultData;
    ULONG DefaultLength;
} RTL_QUERY_REGISTRY_TABLE;

#define RTL_REGISTRY_SERVICES      1
#define RTL_QUERY_REGISTRY_DIRECT  0x20
#define REG_NONE                   0

/* KMUTEX: 32 bytes on NT 3.1 - 4.0; room to spare */
typedef struct {
    ULONG opaque[16];
} KMUTEX;

#define Executive  0
#define KernelMode 0

/* ntoskrnl.exe */
NTSTATUS NTAPI IoCreateDevice(DRIVER_OBJECT *, ULONG, UNICODE_STRING *, ULONG, ULONG, BOOLEAN, DEVICE_OBJECT **);
void NTAPI IoDeleteDevice(DEVICE_OBJECT *);
NTSTATUS NTAPI IoCreateSymbolicLink(UNICODE_STRING *, UNICODE_STRING *);
NTSTATUS NTAPI IoDeleteSymbolicLink(UNICODE_STRING *);
void NTAPI IoCompleteRequest(IRP *, CCHAR);
void NTAPI RtlInitUnicodeString(UNICODE_STRING *, const WCHAR *);
NTSTATUS NTAPI RtlQueryRegistryValues(ULONG, PWSTR, RTL_QUERY_REGISTRY_TABLE *, PVOID, PVOID);
void NTAPI KeInitializeMutex(KMUTEX *, ULONG);
NTSTATUS NTAPI KeWaitForSingleObject(PVOID, ULONG, CCHAR, BOOLEAN, PVOID);
LONG NTAPI KeReleaseMutex(KMUTEX *, BOOLEAN);
/* hal.dll */
UCHAR NTAPI READ_PORT_UCHAR(UCHAR *);
void NTAPI WRITE_PORT_UCHAR(UCHAR *, UCHAR);
void NTAPI KeStallExecutionProcessor(ULONG);

#endif
