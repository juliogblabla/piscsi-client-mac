/*
 * fetch.c - talking to the PiSCSI server with Open Transport.
 *
 * Each run makes a list of requests, one per TCP connection (the server
 * closes the connection after each command). File > Reload makes two:
 *   DEVICES_INFO              -> "PiSCSI Devices"
 *   DEFAULT_IMAGE_FILES_INFO  -> "PiSCSI Images"
 * Insert Image makes an INSERT (or EJECT) first, then the same two, so
 * the files are up to date afterwards. The files are text files in the
 * Preferences folder. The protocol itself (message framing, Protobuf
 * encoding with nanopb) is in piscsi.c.
 *
 * How it works
 * ------------
 * The work is a small state machine (FetchStep). Each step does a little
 * work and returns without waiting, so the user interface stays alive and
 * Stop works at any time:
 *
 *   - The progress dialog runs in ModalDialog() with a *filter procedure*
 *     (FetchFilter). ModalDialog calls the filter for every event it gets,
 *     including null events when nothing is happening, so the filter is a
 *     convenient place to advance the state machine by one step.
 *
 *   - Open Transport is used in *asynchronous* mode. Calls that take time
 *     (opening the resolver or the endpoint, looking up a name, binding,
 *     connecting) return immediately; when the work is done, OT calls our
 *     *notifier* (FetchNotifier) with a completion event such as
 *     T_OPENCOMPLETE or T_BINDCOMPLETE. The notifier runs at "deferred task"
 *     time, outside the normal flow of the program, so it may not call the
 *     Toolbox or allocate memory: it only records the result in the
 *     FetchState, and the next step picks it up from there.
 *
 *   - Connection events ("connected", "server closed the connection") and
 *     incoming data are found by polling with OTLook() and OTRcv(). The
 *     endpoint is also *non-blocking*, so OTSnd/OTRcv never wait: they
 *     return kOTFlowErr / kOTNoDataErr, and we try again on the next event.
 *
 *   - Stop closes the open providers with OTCloseProvider, which also
 *     cancels any operation still in progress on them. The one thing that
 *     can't be cancelled is an *open* that hasn't completed yet (we don't
 *     have its provider until it completes): Stop then shows "Stopping..."
 *     until the open completes, and closes the new provider right away.
 *
 * A file is only written once its whole response has arrived and decoded
 * correctly; on error or Stop, a partly written file is deleted.
 */

#include "fetch.h"
#include "prefs.h"
#include "piscsi.h"
#include "pstr.h"
#include "constants.r"     /* resource IDs, shared with app.r */

#include <OpenTransport.h>
#include <OpenTransportProviders.h>
#include <Dialogs.h>
#include <Gestalt.h>
#include <Memory.h>
#include <Sound.h>
#include <TextUtils.h>
#include <ToolUtils.h>
#include <ctype.h>
#include <string.h>

#define kProgressMax    1000    /* progress bar runs 0..kProgressMax */
#define kPrepProgress   200     /* the part before the first request */
#define kRcvPerEvent    16      /* max OTRcv calls per event, to stay responsive */
#define kMaxResponse    (8L * 1024 * 1024)  /* sanity limit for a response */

#define kMaxRequests    4    /* Force Eject + Insert + the 2 of Reload */

/* One request of a run. */
typedef struct {
    piscsi_interface_PbOperation operation;
    Boolean             hasDevice;  /* send "device" with the command */
    PiscsiDevice        device;     /* its file points into the FetchState */
    const unsigned char *fileName;  /* Pascal string; NULL: no file */
    const char          *sending;   /* status while sending */
    const char          *what;      /* what comes back, for texts */
} PiscsiRequest;

/* The requests of Reload; every run ends with them. */
static const PiscsiRequest kReloadRequests[] = {
    { piscsi_interface_PbOperation_DEVICES_INFO, false, { 0, 0, NULL },
      (const unsigned char *)"\pPiSCSI Devices",
      "Requesting the device list", "the device list" },
    { piscsi_interface_PbOperation_DEFAULT_IMAGE_FILES_INFO, false,
      { 0, 0, NULL },
      (const unsigned char *)"\pPiSCSI Images",
      "Requesting the image list", "the image list" }
};
#define kReloadCount    (sizeof(kReloadRequests) / sizeof(kReloadRequests[0]))

typedef enum {
    kStepCheckOT,       /* is Open Transport + TCP/IP installed? */
    kStepReadPrefs,     /* hostname and port from "PiSCSI Prefs" */
    kStepOpenResolver,  /* host name only: open the DNS resolver (async) */
    kStepLookup,        /* ...wait for it, then start the name lookup (async) */
    kStepWaitLookup,    /* ...wait for the lookup's result */
    /* For each request: */
    kStepOpenEndpoint,  /* open a TCP endpoint (async) */
    kStepBind,          /* ...wait for it, then bind it (async) */
    kStepConnect,       /* ...wait for the bind, then connect (async) */
    kStepWaitConnect,   /* wait for T_CONNECT */
    kStepSend,          /* send the request */
    kStepReceive,       /* receive the length header and the PbResult */
    kStepWriteFile,     /* decode it into the request's file */
    kStepDone,
    kStepFailed,
    kStepStopped        /* the user clicked Stop */
} FetchStep;

typedef struct {
    FetchStep   step;
    short       progress;           /* 0..kProgressMax */
    Boolean     stopRequested;      /* Stop clicked, waiting for an open */

    /* Completion of the asynchronous call in progress. Set "awaiting"
       before making the call; FetchNotifier fills in the rest. volatile:
       they change behind the compiler's back, at deferred task time. */
    volatile OTEventCode awaiting;  /* e.g. T_OPENCOMPLETE, 0 = none */
    volatile Boolean     completed;
    volatile OTResult    completeResult;
    void * volatile      completeCookie;  /* e.g. the new provider */

    Str255      hostname;
    char        cHostname[256];     /* the same, as a C string */
    Str255      port;
    long        portNum;
    Str255      password;           /* empty: none */
    char        cPassword[256];     /* the same, as a C string */
    InetHost    hostAddr;           /* the IP address to connect to */

    InetSvcRef  resolver;           /* DNS resolver, while looking up */
    InetHostInfo hostInfo;          /* the lookup's result */

    /* The requests of this run, the current one and its connection. */
    PiscsiRequest requests[kMaxRequests];
    short       requestCount;
    char        cFile[256];         /* the image file for INSERT */
    short       requestIndex;
    EndpointRef ep;
    InetAddress inetAddr;
    TCall       sndCall;

    UInt8       request[1024];      /* "RASCSI" + length + PbCommand */
    long        requestLen;
    long        requestSent;

    UInt8       rspHeader[kPiscsiHeaderSize];
    long        rspHeaderGot;
    long        rspSize;            /* PbResult size, from the header */
    Ptr         rspData;            /* the PbResult, rspSize bytes */
    long        rspGot;

    FSSpec      fileSpec;
    short       fileRef;
    Boolean     fileOpen;

    char        errorMsg[600];      /* shown in the alert on failure */
} FetchState;

static Boolean     gOTInitialized = false;
static OTNotifyUPP gNotifierUPP = NULL;

/* ------------------------------------------------------------------ */
/* Asynchronous completions                                            */

/* Open Transport calls this at deferred task time for each event on a
   provider opened with our notifier. Rules for notifiers: be quick, don't
   call the Toolbox, don't allocate memory, and only make OT calls that are
   documented as safe there. We just record the completion we wait for;
   other events (T_DATA, T_CONNECT, T_DISCONNECT...) stay pending in the
   endpoint and are picked up with OTLook() / OTRcv() by the steps. */
static pascal void FetchNotifier(void *context, OTEventCode code,
                                 OTResult result, void *cookie)
{
    FetchState *st = (FetchState *)context;

    if (code == st->awaiting && !st->completed) {
        st->completeResult = result;
        st->completeCookie = cookie;
        st->completed = true;       /* set last: the others are ready */
    }
}

/* Call right before starting an asynchronous call. */
static void StartWaiting(FetchState *st, OTEventCode code)
{
    st->completed = false;
    st->awaiting = code;
}

/* True (and stop waiting) once the awaited completion has arrived. */
static Boolean Completed(FetchState *st)
{
    if (!st->completed)
        return false;
    st->awaiting = 0;
    return true;
}

/* ------------------------------------------------------------------ */
/* Errors                                                              */

/* Appending to st->errorMsg (st must be in scope). */
#define ECatC(s)    CCat(st->errorMsg, sizeof(st->errorMsg), (s))
#define ECatP(s)    CCatP(st->errorMsg, sizeof(st->errorMsg), (s))
#define ECatNum(n)  CCatNum(st->errorMsg, sizeof(st->errorMsg), (n))

/* A human-readable name for common errors, or NULL. */
static const char *ErrorText(OSStatus err)
{
    switch (err) {
    case kOTBadNameErr:         return "Host name not found";
    case kOTBadAddressErr:      return "Bad address";
    case kOTNoAddressErr:       return "No address";
    case kECONNREFUSEDErr:      return "Connection refused";
    case kETIMEDOUTErr:         return "Connection timed out";
    case kEHOSTUNREACHErr:      return "No route to host";
    case kENETUNREACHErr:       return "Network is unreachable";
    case kECONNRESETErr:        return "Connection reset by server";
    case kOTOutOfMemoryErr:     return "Out of memory";
    case kOTOutStateErr:        return "Call issued in the wrong endpoint state";
    case dskFulErr:             return "Disk is full";
    case wPrErr:                return "Disk is write-protected";
    case fLckdErr:              return "File is locked";
    case fBsyErr:               return "File is busy";
    case nsvErr:                return "Volume not found";
    case memFullErr:            return "Out of memory";
    default:                    return NULL;
    }
}

/* Finish st->errorMsg with the error details, e.g.
       "\r\rConnection refused (error -3260).", and stop the fetch. */
static void FinishFailure(FetchState *st, OSStatus err)
{
    const char *text = ErrorText(err);

    if (err != noErr) {
        ECatC("\r\r");
        if (text) {
            ECatC(text);
            ECatC(" (error ");
            ECatNum(err);
            ECatC(").");
        } else {
            ECatC("Error ");
            ECatNum(err);
            ECatC(".");
        }
    }
    st->step = kStepFailed;
}

/* Stop the fetch with msg (and err, if not noErr) shown in the alert. */
static void Fail(FetchState *st, const char *msg, OSStatus err)
{
    st->errorMsg[0] = 0;
    ECatC(msg);
    FinishFailure(st, err);
}

/* Like Fail, with "host:port." after the message:
       "Could not connect to example.com:80." */
static void FailWithHost(FetchState *st, const char *msg, OSStatus err)
{
    st->errorMsg[0] = 0;
    ECatC(msg);
    ECatP(st->hostname);
    ECatC(":");
    ECatP(st->port);
    ECatC(".");
    FinishFailure(st, err);
}

/* ------------------------------------------------------------------ */
/* Progress dialog                                                     */

/* True if Color QuickDraw is present and the main screen shows more than
   two colors (a 1-bit screen would turn any color into black). */
static Boolean CanDrawInColor(void)
{
    long      qdVersion;
    GDHandle  mainDevice;

    if (Gestalt(gestaltQuickdrawVersion, &qdVersion) != noErr ||
        qdVersion < gestalt8BitQD)
        return false;   /* original black-and-white QuickDraw */

    mainDevice = GetMainDevice();
    return mainDevice != NULL && (**(**mainDevice).gdPMap).pixelSize > 1;
}

/* User item draw procedure: the Dialog Manager calls it on update events. */
static pascal void DrawProgressBar(DialogPtr dlg, short item)
{
    FetchState *st = (FetchState *)GetWRefCon(dlg);
    short  type;
    Handle h;
    Rect   box, done;

    GetDialogItem(dlg, item, &type, &h, &box);
    FrameRect(&box);
    InsetRect(&box, 1, 1);

    done = box;
    done.right = box.left +
        (short)(((long)(box.right - box.left) * st->progress) / kProgressMax);

    if (CanDrawInColor()) {
        /* Paint with QuickDraw's standard named blue. ForeColor() takes
           one of the eight original QuickDraw colors (blackColor,
           blueColor, ...); Color QuickDraw shows blueColor as pure blue. */
        RGBColor savedFore;

        GetForeColor(&savedFore);
        ForeColor(blueColor);
        PaintRect(&done);
        RGBForeColor(&savedFore);   /* leave the port as we found it */
    } else {
        /* Black-and-white screen or no Color QuickDraw: gray pattern. */
        FillRect(&done, &qd.dkGray);
    }

    box.left = done.right;
    EraseRect(&box);
}

static void SetProgress(DialogPtr dlg, FetchState *st, short progress)
{
    if (progress > kProgressMax)
        progress = kProgressMax;
    if (progress == st->progress)
        return;
    st->progress = progress;
    SetPort(dlg);
    DrawProgressBar(dlg, kFetchBar);
}

static void SetStatus(DialogPtr dlg, ConstStr255Param text)
{
    short  type;
    Handle h;
    Rect   box;

    GetDialogItem(dlg, kFetchStatus, &type, &h, &box);
    SetDialogItemText(h, text);     /* redraws the item right away */
}

static void SetStatusC(DialogPtr dlg, const char *text)
{
    Str255 s;
    s[0] = 0;
    PCatC(s, text);
    SetStatus(dlg, s);
}

/* Progress within the current request: 0..1000 of its share of the bar
   (the bar is split between the preparation and the requests). */
static void SetRequestProgress(DialogPtr dlg, FetchState *st, short perMille)
{
    long share = (kProgressMax - kPrepProgress) / (long)st->requestCount;

    SetProgress(dlg, st, (short)(kPrepProgress + st->requestIndex * share +
                                 share * perMille / 1000));
}

/* ------------------------------------------------------------------ */
/* The steps                                                           */

static void StepCheckOT(DialogPtr dlg, FetchState *st)
{
    long     response;
    OSStatus err;

    SetStatusC(dlg, "Checking for Open Transport\xC9");

    if (Gestalt(gestaltOpenTpt, &response) != noErr ||
        !(response & gestaltOpenTptPresentMask)) {
        Fail(st, "Open Transport is not installed.", noErr);
        return;
    }
    if (!(response & gestaltOpenTptTCPPresentMask)) {
        Fail(st, "Open Transport TCP/IP is not installed.", noErr);
        return;
    }

    if (!gOTInitialized) {
        err = InitOpenTransport();
        if (err != noErr) {
            Fail(st, "Open Transport could not be started.", err);
            return;
        }
        gOTInitialized = true;
    }

    SetProgress(dlg, st, 50);
    st->step = kStepReadPrefs;
}

static void StepReadPrefs(DialogPtr dlg, FetchState *st)
{
    OSErr err;

    SetStatusC(dlg, "Reading preferences\xC9");

    err = LoadPrefs(st->hostname, st->port, st->password);
    if (err == fnfErr) {
        Fail(st, "The \"PiSCSI Prefs\" file was not found. "
                 "Use Preferences\xC9 in the File menu to set the hostname and port.",
             noErr);
        return;
    }
    if (err != noErr) {
        Fail(st, "The \"PiSCSI Prefs\" file could not be read.", err);
        return;
    }
    if (st->hostname[0] == 0) {
        Fail(st, "No Hostname is set in the preferences.", noErr);
        return;
    }

    /* No Port line means the default port. */
    if (st->port[0] == 0) {
        st->portNum = kPiscsiDefaultPort;
        NumToString(st->portNum, st->port);     /* for the status texts */
    } else if (!ParsePort(st->port, &st->portNum)) {
        Fail(st, "The Port in the preferences must be a number "
                 "from 1 to 65535.", noErr);
        return;
    }

    /* OTInetStringToHost converts a dotted-decimal IPv4 address such as
       "10.0.2.2" into an InetHost; it returns an error for anything else,
       which we then treat as a host name to look up. */
    CopyPascalStringToC(st->hostname, st->cHostname);
    CopyPascalStringToC(st->password, st->cPassword);
    SetProgress(dlg, st, 100);
    if (OTInetStringToHost(st->cHostname, &st->hostAddr) == noErr)
        st->step = kStepOpenEndpoint;   /* an IP address: no lookup */
    else
        st->step = kStepOpenResolver;
}

/* ---- Name lookup (host names only) ---- */

static void StepOpenResolver(DialogPtr dlg, FetchState *st)
{
    Str255   status;
    OSStatus err;

    status[0] = 0;
    PCatC(status, "Looking up ");
    PCatP(status, st->hostname);
    PCatC(status, "\xC9");
    SetStatus(dlg, status);

    StartWaiting(st, T_OPENCOMPLETE);
    err = OTAsyncOpenInternetServices(kDefaultInternetServicesPath, 0,
                                      gNotifierUPP, st);
    if (err != noErr) {
        st->awaiting = 0;
        Fail(st, "Could not open the name resolver.", err);
        return;
    }
    st->step = kStepLookup;
}

static void StepLookup(DialogPtr dlg, FetchState *st)
{
    OSStatus err;

    if (!Completed(st))
        return;                         /* resolver still opening */
    if (st->completeResult != noErr) {
        Fail(st, "Could not open the name resolver.", st->completeResult);
        return;
    }
    st->resolver = (InetSvcRef)st->completeCookie;
    SetProgress(dlg, st, 150);

    /* cHostname and hostInfo must stay valid until the lookup completes:
       they live in the FetchState, not on the stack. */
    StartWaiting(st, T_DNRSTRINGTOADDRCOMPLETE);
    err = OTInetStringToAddress(st->resolver, st->cHostname, &st->hostInfo);
    if (err != noErr) {
        st->awaiting = 0;
        FailWithHost(st, "Could not look up ", err);
        return;
    }
    st->step = kStepWaitLookup;
}

static void StepWaitLookup(DialogPtr dlg, FetchState *st)
{
    if (!Completed(st))
        return;                         /* lookup still in progress */

    OTCloseProvider(st->resolver);      /* not needed any more */
    st->resolver = NULL;

    if (st->completeResult != noErr) {
        st->errorMsg[0] = 0;
        ECatC("Could not find the host \"");
        ECatP(st->hostname);
        ECatC("\".");
        FinishFailure(st, st->completeResult);
        return;
    }
    st->hostAddr = st->hostInfo.addrs[0];   /* the first of its addresses */

    SetProgress(dlg, st, 200);
    st->step = kStepOpenEndpoint;
}

/* ---- TCP connection ---- */

static void StepOpenEndpoint(DialogPtr dlg, FetchState *st)
{
    OSStatus err;

    /* A new connection for each request: reset the per-request state. */
    st->requestLen = 0;
    st->requestSent = 0;
    st->rspHeaderGot = 0;
    st->rspSize = 0;
    st->rspGot = 0;
    SetRequestProgress(dlg, st, 0);

    SetStatusC(dlg, "Opening a TCP endpoint\xC9");

    /* An endpoint opened with OTAsyncOpenEndpoint is in asynchronous mode
       and reports to our notifier. */
    StartWaiting(st, T_OPENCOMPLETE);
    err = OTAsyncOpenEndpoint(OTCreateConfiguration(kTCPName), 0, NULL,
                              gNotifierUPP, st);
    if (err != noErr) {
        st->awaiting = 0;
        Fail(st, "Could not open a TCP endpoint.", err);
        return;
    }
    st->step = kStepBind;
}

static void StepBind(DialogPtr dlg, FetchState *st)
{
    OSStatus err;

    if (!Completed(st))
        return;                         /* endpoint still opening */
    if (st->completeResult != noErr) {
        Fail(st, "Could not open a TCP endpoint.", st->completeResult);
        return;
    }
    st->ep = (EndpointRef)st->completeCookie;
    OTSetNonBlocking(st->ep);           /* OTSnd/OTRcv never wait */
    SetRequestProgress(dlg, st, 50);

    /* A new endpoint is "unbound" (state T_UNBND). It must be bound to a
       local address before OTConnect; otherwise OTConnect fails with
       kOTOutStateErr (-3155). NULL means "any local address and port",
       which is what a client wants. */
    StartWaiting(st, T_BINDCOMPLETE);
    err = OTBind(st->ep, NULL, NULL);
    if (err != noErr) {
        st->awaiting = 0;
        Fail(st, "Could not bind the TCP endpoint.", err);
        return;
    }
    st->step = kStepConnect;
}

static void StepConnect(DialogPtr dlg, FetchState *st)
{
    Str255   status;
    char     ipString[32];
    OSStatus err;

    if (!Completed(st))
        return;                         /* bind still in progress */
    if (st->completeResult != noErr) {
        Fail(st, "Could not bind the TCP endpoint.", st->completeResult);
        return;
    }
    SetRequestProgress(dlg, st, 100);

    /* "Connecting to example.com (93.184.215.14), port 80..." */
    OTInetHostToString(st->hostAddr, ipString);
    status[0] = 0;
    PCatC(status, "Connecting to ");
    PCatP(status, st->hostname);
    if (strcmp(ipString, st->cHostname) != 0) {
        PCatC(status, " (");
        PCatC(status, ipString);
        PCatC(status, ")");
    }
    PCatC(status, ", port ");
    PCatP(status, st->port);
    PCatC(status, "\xC9");
    SetStatus(dlg, status);

    OTInitInetAddress(&st->inetAddr, (InetPort)st->portNum, st->hostAddr);
    OTMemzero(&st->sndCall, sizeof(st->sndCall));
    st->sndCall.addr.buf = (UInt8 *)&st->inetAddr;
    st->sndCall.addr.len = sizeof(InetAddress);

    /* Asynchronous: normally returns kOTNoDataErr ("in progress"). The
       outcome (T_CONNECT or T_DISCONNECT) is found with OTLook in
       StepWaitConnect. kOTLookErr means such an event is already
       pending. */
    err = OTConnect(st->ep, &st->sndCall, NULL);
    if (err == kOTNoDataErr || err == noErr || err == kOTLookErr) {
        st->step = kStepWaitConnect;
    } else {
        FailWithHost(st, "Could not connect to ", err);
    }
}

/* A disconnect event: fetch the reason and turn it into an OSStatus. */
static OSStatus DisconnectReason(FetchState *st)
{
    TDiscon discon;

    OTMemzero(&discon, sizeof(discon));
    if (OTRcvDisconnect(st->ep, &discon) == noErr && discon.reason != 0)
        return E2OSStatus(discon.reason);
    return kECONNRESETErr;
}

static void StepWaitConnect(DialogPtr dlg, FetchState *st)
{
    OTResult event = OTLook(st->ep);
    OSStatus err;

    if (event == T_CONNECT) {
        err = OTRcvConnect(st->ep, NULL);
        if (err == kOTLookErr)
            return;     /* another event is pending: look again next time */
        if (err != noErr) {
            FailWithHost(st, "Could not connect to ", err);
            return;
        }
        SetRequestProgress(dlg, st, 200);
        st->step = kStepSend;
    } else if (event == T_DISCONNECT) {
        FailWithHost(st, "Could not connect to ", DisconnectReason(st));
    }
    /* Otherwise: still connecting; try again on the next event. */
}

/* ---- Sending and receiving ---- */

/* Start sending the current request (the connection is open). */
static void StepSend(DialogPtr dlg, FetchState *st)
{
    const PiscsiRequest *req = &st->requests[st->requestIndex];
    OTResult result;

    if (st->requestLen == 0) {
        Str255 status;

        status[0] = 0;
        PCatC(status, req->sending);
        PCatC(status, "\xC9");
        SetStatus(dlg, status);

        st->requestLen = PiscsiBuildRequest(req->operation,
                                            req->hasDevice ? &req->device
                                                           : NULL,
                                            st->cPassword, st->request,
                                            sizeof(st->request));
        if (st->requestLen <= 0) {
            st->requestLen = 0;
            Fail(st, "The request could not be encoded.", noErr);
            return;
        }
    }

    result = OTSnd(st->ep, st->request + st->requestSent,
                   st->requestLen - st->requestSent, 0);
    if (result > 0) {
        st->requestSent += result;
    } else if (result == kOTFlowErr) {
        return;     /* send buffer full: try again on the next event */
    } else if (result == kOTLookErr) {
        /* An event is pending: find out which one. */
        OTResult event = OTLook(st->ep);

        if (event == T_DISCONNECT) {
            Fail(st, "The server closed the connection while the request "
                     "was being sent.", DisconnectReason(st));
        } else if (event == T_ORDREL) {
            OTRcvOrderlyDisconnect(st->ep);
            Fail(st, "The server closed the connection before the request "
                     "was sent.", noErr);
        }
        /* Other events (e.g. T_GODATA: "you may send again") need no
           action: just retry on the next event. */
        return;
    } else {
        Fail(st, "The request could not be sent.", result);
        return;
    }

    if (st->requestSent < st->requestLen)
        return;     /* the rest goes out on the next event */

    SetRequestProgress(dlg, st, 250);
    st->step = kStepReceive;
}

/* Show "Receiving the device list: 1234 of 5678 bytes" and advance the
   progress bar from 25% to 90% of this request. */
static void ShowReceiveProgress(DialogPtr dlg, FetchState *st)
{
    Str255 status;

    status[0] = 0;
    PCatC(status, "Receiving ");
    PCatC(status, st->requests[st->requestIndex].what);
    PCatC(status, ": ");
    PCatNum(status, st->rspGot);
    PCatC(status, " of ");
    PCatNum(status, st->rspSize);
    PCatC(status, " bytes");
    SetStatus(dlg, status);

    if (st->rspSize > 0) {
        long perMille = st->rspSize >= 1000000L
                      ? st->rspGot / (st->rspSize / 1000)
                      : st->rspGot * 1000 / st->rspSize;
        SetRequestProgress(dlg, st, 250 + (short)(perMille * 650 / 1000));
    }
}

/* The length header is complete: check it and get memory for the
   message. */
static void HeaderReceived(FetchState *st)
{
    st->rspSize = PiscsiMessageLength(st->rspHeader);
    if (st->rspSize < 0 || st->rspSize > kMaxResponse) {
        Fail(st, "The response from PiSCSI has an invalid length.", noErr);
        return;
    }

    /* NewPtr(0) is fine too: an empty PbResult is a valid message. */
    st->rspData = NewPtr(st->rspSize);
    if (st->rspData == NULL) {
        st->errorMsg[0] = 0;
        ECatC("There is not enough memory for ");
        ECatC(st->requests[st->requestIndex].what);
        ECatC(" (");
        ECatNum(st->rspSize);
        ECatC(" bytes). Try giving PiSCSI more memory in its "
              "Get Info window.");
        FinishFailure(st, noErr);
    }
}

static void StepReceive(DialogPtr dlg, FetchState *st)
{
    long  before = st->rspHeaderGot + st->rspGot;
    short n;

    for (n = 0; n < kRcvPerEvent && st->step == kStepReceive; n++) {
        OTFlags  flags;
        OTResult result;

        /* First the 4-byte length, then the message itself. Ask OTRcv
           for exactly what is still missing. */
        if (st->rspHeaderGot < kPiscsiHeaderSize)
            result = OTRcv(st->ep, st->rspHeader + st->rspHeaderGot,
                           kPiscsiHeaderSize - st->rspHeaderGot, &flags);
        else if (st->rspGot < st->rspSize)
            result = OTRcv(st->ep, st->rspData + st->rspGot,
                           st->rspSize - st->rspGot, &flags);
        else
            result = 0;     /* nothing left to read (empty message) */

        if (result > 0) {
            if (st->rspHeaderGot < kPiscsiHeaderSize) {
                st->rspHeaderGot += result;
                if (st->rspHeaderGot == kPiscsiHeaderSize)
                    HeaderReceived(st);
            } else {
                st->rspGot += result;
            }
        } else if (result == kOTNoDataErr) {
            break;  /* nothing more right now */
        } else if (result == kOTLookErr) {
            /* The server closed the connection before sending everything. */
            OTResult event = OTLook(st->ep);
            OSStatus reason = noErr;

            if (event == T_ORDREL)
                OTRcvOrderlyDisconnect(st->ep);
            else if (event == T_DISCONNECT)
                reason = DisconnectReason(st);
            else
                break;  /* another event: just try again */

            st->errorMsg[0] = 0;
            if (st->rspHeaderGot == 0) {
                /* Not a byte: e.g. INSERT for a device that has no image
                   files, which the server answers by just closing. */
                ECatC("The server closed the connection "
                                    "without sending ");
                ECatC(st->requests[st->requestIndex].what);
                ECatC(". Check PiSCSI's log for details.");
            } else {
                ECatC("The server closed the connection "
                                    "before sending all of ");
                ECatC(st->requests[st->requestIndex].what);
                ECatC(".");
            }
            FinishFailure(st, reason);
        } else if (result != 0) {
            Fail(st, "An error occurred while receiving the response.",
                 result);
        }

        /* Complete? (rspData is set once the header is in.) */
        if (st->step == kStepReceive && st->rspData != NULL &&
            st->rspGot == st->rspSize) {
            st->step = kStepWriteFile;
        }
    }

    if (st->rspHeaderGot + st->rspGot != before && st->rspData != NULL)
        ShowReceiveProgress(dlg, st);
}

/* ---- Writing the file ---- */

/* Close and forget the current file; delete it if it's incomplete. */
static void CloseFile(FetchState *st, Boolean deleteIt)
{
    if (st->fileOpen) {
        FSClose(st->fileRef);
        st->fileOpen = false;
        if (deleteIt)
            FSpDelete(&st->fileSpec);
        FlushVol(NULL, st->fileSpec.vRefNum);
    }
}

/* The current request is complete: on to the next one, or done. */
static void NextRequest(DialogPtr dlg, FetchState *st)
{
    SetRequestProgress(dlg, st, 1000);
    st->requestIndex++;
    if (st->requestIndex < st->requestCount) {
        st->step = kStepOpenEndpoint;
    } else {
        SetStatusC(dlg, "Done.");
        st->step = kStepDone;
    }
}

static void StepWriteFile(DialogPtr dlg, FetchState *st)
{
    const PiscsiRequest *req = &st->requests[st->requestIndex];
    Str255 status;
    char   errorText[512];
    long   itemCount;
    OSErr  err;

    /* We have the whole response: the connection isn't needed any more.
       (The server closes it from its side as well.) */
    OTCloseProvider(st->ep);
    st->ep = kOTInvalidEndpointRef;

    if (req->fileName == NULL) {
        /* No file (INSERT, EJECT): just check the result. */
        err = PiscsiWriteResult(req->operation, (const UInt8 *)st->rspData,
                                st->rspSize, 0, &itemCount,
                                errorText, sizeof(errorText));
        DisposePtr(st->rspData);
        st->rspData = NULL;
        if (err != noErr) {
            Fail(st, errorText, noErr);
            return;
        }
        NextRequest(dlg, st);
        return;
    }

    status[0] = 0;
    PCatC(status, "Writing \"");
    PCatP(status, req->fileName);
    PCatC(status, "\"\xC9");
    SetStatus(dlg, status);

    err = GetPrefsFolderFileSpec(req->fileName, true, &st->fileSpec);
    if (err == noErr || err == fnfErr)
        err = CreateTextFile(&st->fileSpec, &st->fileRef);
    if (err != noErr) {
        st->errorMsg[0] = 0;
        ECatC("The file \"");
        ECatP(req->fileName);
        ECatC("\" could not be created.");
        FinishFailure(st, err);
        return;
    }
    st->fileOpen = true;

    /* Decode the PbResult; this writes the file's lines. */
    err = PiscsiWriteResult(req->operation, (const UInt8 *)st->rspData,
                            st->rspSize, st->fileRef, &itemCount,
                            errorText, sizeof(errorText));
    DisposePtr(st->rspData);
    st->rspData = NULL;

    if (err == kPiscsiResultErr) {
        Fail(st, errorText, noErr);
        return;
    }
    if (err != noErr) {
        st->errorMsg[0] = 0;
        ECatC("The file \"");
        ECatP(req->fileName);
        ECatC("\" could not be written.");
        FinishFailure(st, err);
        return;
    }
    CloseFile(st, false);
    NextRequest(dlg, st);
}

/* Do one step of work. */
static void RunFetchStep(DialogPtr dlg, FetchState *st)
{
    switch (st->step) {
    case kStepCheckOT:      StepCheckOT(dlg, st);       break;
    case kStepReadPrefs:    StepReadPrefs(dlg, st);     break;
    case kStepOpenResolver: StepOpenResolver(dlg, st);  break;
    case kStepLookup:       StepLookup(dlg, st);        break;
    case kStepWaitLookup:   StepWaitLookup(dlg, st);    break;
    case kStepOpenEndpoint: StepOpenEndpoint(dlg, st);  break;
    case kStepBind:         StepBind(dlg, st);          break;
    case kStepConnect:      StepConnect(dlg, st);       break;
    case kStepWaitConnect:  StepWaitConnect(dlg, st);   break;
    case kStepSend:         StepSend(dlg, st);          break;
    case kStepReceive:      StepReceive(dlg, st);       break;
    case kStepWriteFile:    StepWriteFile(dlg, st);     break;
    case kStepDone:
    case kStepFailed:
    case kStepStopped:      break;
    }
}

static Boolean IsFinished(FetchState *st)
{
    return st->step == kStepDone || st->step == kStepFailed ||
           st->step == kStepStopped;
}

/* ------------------------------------------------------------------ */
/* Stop                                                                */

/* Finish stopping, unless an open is still in progress: we can only
   close a provider once its open has completed and given it to us. */
static void FinishStop(FetchState *st)
{
    if (st->awaiting == T_OPENCOMPLETE) {
        if (!st->completed)
            return;                     /* keep waiting */
        if (st->completeResult == noErr)
            OTCloseProvider((ProviderRef)st->completeCookie);
        st->awaiting = 0;
    }
    st->step = kStepStopped;    /* Cleanup closes everything else */
}

static void RequestStop(DialogPtr dlg, FetchState *st)
{
    short  type;
    Handle h;
    Rect   box;

    st->stopRequested = true;
    SetStatusC(dlg, "Stopping\xC9");

    /* Dim the Stop button: it has done its job. */
    GetDialogItem(dlg, kFetchStop, &type, &h, &box);
    HiliteControl((ControlHandle)h, 255);

    FinishStop(st);
}

/* Close the connection and the resolver, free the response, and close
   the file (deleting it if it's incomplete). Closing a provider also
   cancels whatever asynchronous operation (lookup, bind, connect) is
   still in progress on it, and its notifier is not called any more.
   Safe to call more than once. */
static void Cleanup(FetchState *st)
{
    if (st->resolver != NULL) {
        OTCloseProvider(st->resolver);
        st->resolver = NULL;
    }
    if (st->ep != kOTInvalidEndpointRef) {
        OTCloseProvider(st->ep);
        st->ep = kOTInvalidEndpointRef;
    }
    if (st->rspData != NULL) {
        DisposePtr(st->rspData);
        st->rspData = NULL;
    }
    CloseFile(st, true);    /* still open only if it's incomplete */
}

/* ------------------------------------------------------------------ */
/* ModalDialog filter: runs the state machine                          */

static pascal Boolean FetchFilter(DialogPtr dlg, EventRecord *event,
                                  short *itemHit)
{
    FetchState    *st = (FetchState *)GetWRefCon(dlg);
    ModalFilterUPP stdFilter;

    if (st->stopRequested)
        FinishStop(st);
    else
        RunFetchStep(dlg, st);

    /* Finished, failed or stopped: make ModalDialog return. */
    if (IsFinished(st)) {
        *itemHit = kFetchStop;
        return true;
    }

    /* Let the standard filter handle Esc / Cmd-. (mapped to Stop by
       SetDialogCancelItem) and the default-button keys. */
    if (GetStdFilterProc(&stdFilter) == noErr)
        return InvokeModalFilterUPP(dlg, event, itemHit, stdFilter);
    return false;
}

/* ------------------------------------------------------------------ */

/* Make the requests (count of them, at most kMaxRequests) with a progress
   dialog. file, if not NULL, is copied into the state and becomes the
   file of the INSERT request. */
static Boolean RunRequests(const PiscsiRequest *requests, short count,
                           ConstStr255Param file)
{
    static ModalFilterUPP filterUPP = NULL;
    static UserItemUPP    drawBarUPP = NULL;
    FetchState *st;
    DialogPtr   dlg;
    short       itemHit, type, i;
    Handle      h;
    Rect        box;
    Boolean     done;

    if (filterUPP == NULL) {
        filterUPP    = NewModalFilterUPP(FetchFilter);
        drawBarUPP   = NewUserItemUPP(DrawProgressBar);
        gNotifierUPP = NewOTNotifyUPP(FetchNotifier);
    }

    /* Allocate the state in the heap rather than on the stack. */
    st = (FetchState *)NewPtrClear(sizeof(FetchState));
    if (st == NULL) {
        SysBeep(10);
        return false;
    }
    st->step = kStepCheckOT;
    st->ep = kOTInvalidEndpointRef;
    st->resolver = NULL;

    /* Copy the requests: the state must not point to the caller's
       (stack) variables. */
    BlockMoveData(requests, st->requests, count * sizeof(PiscsiRequest));
    st->requestCount = count;
    if (file != NULL) {
        CopyPascalStringToC(file, st->cFile);
        for (i = 0; i < count; i++)
            if (st->requests[i].operation ==
                piscsi_interface_PbOperation_INSERT)
                st->requests[i].device.file = st->cFile;
    }

    dlg = GetNewDialog(kFetchDialogID, NULL, (WindowPtr)-1);
    if (dlg == NULL) {
        DisposePtr((Ptr)st);
        SysBeep(10);
        return false;
    }
    SetWRefCon(dlg, (long)st);

    /* Attach the drawing procedure to the progress bar's user item. */
    GetDialogItem(dlg, kFetchBar, &type, &h, &box);
    SetDialogItem(dlg, kFetchBar, type, (Handle)drawBarUPP, &box);

    SetDialogCancelItem(dlg, kFetchStop);   /* Esc / Cmd-. press Stop */
    ShowWindow(dlg);

    for (;;) {
        ModalDialog(filterUPP, &itemHit);
        if (IsFinished(st))
            break;
        if (itemHit == kFetchStop && !st->stopRequested) {
            RequestStop(dlg, st);
            if (IsFinished(st))
                break;
            /* Otherwise an open is still in progress: keep running
               ModalDialog; the filter finishes stopping when it ends. */
        }
    }

    /* Nothing asynchronous may be left running after this: the notifier
       uses st, which is freed below. */
    Cleanup(st);
    DisposeDialog(dlg);

    if (st->step == kStepFailed) {
        ShowErrorAlert(st->errorMsg);
    }

    done = (st->step == kStepDone);
    DisposePtr((Ptr)st);
    return done;
}

Boolean DoFetch(void)
{
    return RunRequests(kReloadRequests, kReloadCount, NULL);
}

/* One request on the device id:unit. */
static void SetDeviceRequest(PiscsiRequest *request,
                             piscsi_interface_PbOperation operation,
                             const char *sending, short id, short unit)
{
    request->operation = operation;
    request->hasDevice = true;
    request->device.id = id;
    request->device.unit = unit;
    request->device.file = NULL;        /* INSERT: set by RunRequests */
    request->fileName = NULL;           /* the result goes to no file */
    request->sending = sending;
    request->what = "a reply";
}

/* The requests of one or two operations on a device (first, then
   second unless it is NO_OPERATION), then Reload. */
static void RunDeviceCommands(short id, short unit,
                              piscsi_interface_PbOperation first,
                              const char *firstSending,
                              piscsi_interface_PbOperation second,
                              const char *secondSending,
                              ConstStr255Param file)
{
    PiscsiRequest requests[kMaxRequests];
    short         count = 0;

    SetDeviceRequest(&requests[count++], first, firstSending, id, unit);
    if (second != piscsi_interface_PbOperation_NO_OPERATION)
        SetDeviceRequest(&requests[count++], second, secondSending, id,
                         unit);
    BlockMoveData(kReloadRequests, &requests[count], sizeof(kReloadRequests));
    (void)RunRequests(requests, count + kReloadCount, file);
}

void FetchInsertImage(short id, short unit, ConstStr255Param file)
{
    RunDeviceCommands(id, unit,
                      piscsi_interface_PbOperation_INSERT,
                      "Inserting the image",
                      piscsi_interface_PbOperation_NO_OPERATION, NULL, file);
}

void FetchForceEject(short id, short unit)
{
    RunDeviceCommands(id, unit,
                      piscsi_interface_PbOperation_EJECT,
                      "Ejecting the image",
                      piscsi_interface_PbOperation_NO_OPERATION, NULL, NULL);
}

void FetchEjectAndInsert(short id, short unit, ConstStr255Param file)
{
    RunDeviceCommands(id, unit,
                      piscsi_interface_PbOperation_EJECT,
                      "Ejecting the image",
                      piscsi_interface_PbOperation_INSERT,
                      "Inserting the image", file);
}

void FetchShutdown(void)
{
    if (gOTInitialized) {
        CloseOpenTransport();
        gOTInitialized = false;
    }
}
