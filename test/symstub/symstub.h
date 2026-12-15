#pragma once
#include <string.h>
typedef void TAny; typedef int TInt; typedef unsigned int TUint; typedef unsigned char TUint8; typedef unsigned short TUint16; typedef unsigned int TUint32; typedef int TBool; typedef short TInt16; typedef long long TInt64;
#define EFalse 0
#define ETrue 1
#define NULL 0
#define IMPORT_C
#define NONSHARABLE_CLASS(x) class x
enum TLeave { ELeave };
inline void* operator new(__SIZE_TYPE__ s, TLeave) { return ::operator new(s); }
#define KErrNone 0
#define KErrNotFound -1
#define KErrCancel -3
#define KErrNoMemory -4
#define KErrNotSupported -5
#define KErrNotReady -18
#define KErrCorrupt -20
#define KErrAbort -39
#define KRequestPending 0x80000001
#define _LIT(n,s) static const TDesC n(s)
#define _L(s) TDesC(s)
#define _L8(s) TDesC(s)
#define TRAP(e,x) { e=0; x; }
#define TRAPD(e,x) TInt e=0; x;
#define I64LOW(x) ((unsigned)(x))
struct TChar { TChar(int c):c(c){} int c; };
struct TDesC { const char* p; const TUint8* Ptr() const {return 0;} TDesC(const char* s=""):p(s){} TInt Length() const {return 0;} TDesC Left(TInt) const {return *this;} };
typedef unsigned short TText;
typedef TDesC TDesC8;
struct TPtrC8 : TDesC { TPtrC8(const TUint8*,TInt){} TPtrC8(const char* =""){} }; struct TPtrC : TDesC { TPtrC(const TDesC& d):TDesC(d){} TPtrC(const TText*){} };
struct TDes : TDesC { const TUint8* Ptr() const {return 0;} TDes Left(TInt) const {return *this;} void Insert(TInt,const TDesC&){} TInt MaxLength() const {return 64;} void Zero(){} void Append(const TChar&){} void Append(const TDesC&){} void Copy(const TDesC&){} };
template<int N> struct TBuf : TDes { TBuf(){} TBuf(const TDesC&){} void Copy(const TDesC&){} void Append(const TDesC&){} void Append(const TChar&){} void Format(const TDesC&, ...){} };
#define _S(s) ((const TText*)(s))
template<int N> struct TBuf8 : TDesC { const TUint8* Ptr() const {return 0;} TUint8& operator[](TInt){static TUint8 z; return z;} void Copy(const TDesC&){} TInt Length() const {return 0;} TInt MaxLength() const {return N;} void Append(const TDesC&){} template<class T> void Append(const T&){} void Format(const TDesC&, ...){} };
struct TPtr8 : TDesC { TPtr8(TUint8*,TInt,TInt){} void Set(TUint8*,TInt,TInt){} void SetLength(TInt){} TInt Length() const {return 0;} };
typedef TBuf<256> TFileName;
struct TSize { int iWidth,iHeight; };
struct TPoint { int iX,iY; TPoint(int x=0,int y=0):iX(x),iY(y){} };
struct TRect { TRect(){} TRect(TPoint, TSize){} TSize Size() const { return TSize(); } TInt Height() const { return 240; } TInt Width() const { return 320; } };
struct TTime { void UniversalTime(){} struct TTimeIntervalMicroSeconds MicroSecondsFrom(const TTime&) const; };
struct TTimeIntervalMicroSeconds { TInt64 Int64() const {return 0;} };
inline TTimeIntervalMicroSeconds TTime::MicroSecondsFrom(const TTime&) const { return TTimeIntervalMicroSeconds(); }
struct CBase { virtual ~CBase(){} };
struct TRequestStatus { TInt Int() const {return 0;} TRequestStatus& operator=(TInt){return *this;} };
struct RHeap { TInt Compress() { return 0; } TInt Available(TInt& aBiggest) const { aBiggest = 0; return 0; } };
struct RChunk { TInt CreateLocal(TInt, TInt) { return KErrNoMemory; } TUint8* Base() const { return 0; } void Close() {} };
struct User { static TInt LeaveIfError(TInt); static void* Alloc(TInt); static void* AllocL(TInt); static void* AllocZL(TInt); static void Free(void*); static void After(TInt); static void WaitForRequest(TRequestStatus&); static void ResetInactivityTime(); static RHeap& Heap(); };
struct Mem { static void FillZ(void*,TInt); static void Fill(void*,TInt,TInt); static void Copy(void*,const void*,TInt); static TInt Compare(const TUint8*,TInt,const TUint8*,TInt); };
namespace HALData { enum TAttribute { EMachineUid=0, ECPUSpeed, EMemoryRAM, EMemoryRAMFree }; }
struct HAL { static TInt Get(HALData::TAttribute, TInt& aVal) { aVal = 0; return 0; } };
enum TSeek { ESeekStart=0, ESeekCurrent, ESeekEnd };
template<int N> struct TBuf8;
struct RFile { TInt Open(struct RFs&,const TDesC&,TUint); TInt Replace(struct RFs&,const TDesC&,TUint); TInt Size(TInt&); TInt Seek(TSeek, TInt&) { return 0; } TInt Read(TPtr8&,TInt); TInt Read(TInt,TPtr8&,TInt); template<class T> TInt Write(const T&){return 0;} void Close(); };
struct RFs { TInt Connect(); void Close(); TInt PrivatePath(TDesC&); TInt MkDirAll(const TDesC&); };
struct RProcess { TFileName FileName(); };
enum { EFileRead=1, EFileShareReadersOnly=2, EFileWrite=4 };

struct CleanupStack { static void PushL(void*); static void Pop(void*); };
enum TDisplayMode { EColor64K, EColor16MU, EColor16MA };
struct TAcceleratedBitmapInfo { TDisplayMode iDisplayMode; int iLinePitch; void* iAddress; };
struct RWindow { void SetRequiredDisplayMode(TDisplayMode); };
struct CFbsBitmap {};
struct RDirectScreenAccess { enum TTerminationReasons { ETerminateCancel, ETerminateRegion }; };
struct MDirectScreenAccess { virtual void Restart(RDirectScreenAccess::TTerminationReasons)=0; virtual void AbortNow(RDirectScreenAccess::TTerminationReasons)=0; };
struct CDirectScreenAccess { static CDirectScreenAccess* NewL(struct RWsSession&, struct CWsScreenDevice&, RWindow&, MDirectScreenAccess&); void StartL(); void Cancel(); };
struct CDirectScreenBitmap { enum TSettingsFlags { ENone, EDoubleBuffer }; static CDirectScreenBitmap* NewL(); TInt Create(const TRect&, TSettingsFlags); void BeginUpdate(TAcceleratedBitmapInfo&); void EndUpdate(TRequestStatus&); void Close(); };
struct RWsSession { void Flush(); };
struct CWsScreenDevice {};
struct CCoeEnv { static CCoeEnv* Static(); RWsSession& WsSession(); CWsScreenDevice* ScreenDevice(); };
#define KRgbBlack 0
#define KRgbWhite 1
struct CGraphicsContext { enum TBrushStyle { ESolidBrush }; };
struct CFont {};
struct CWindowGc { void SetBrushColor(int); void SetBrushStyle(CGraphicsContext::TBrushStyle); void Clear(const TRect&); void SetPenColor(int); void UseFont(const CFont*); void DiscardFont(); void DrawText(const TDesC&, TPoint); };
struct CAppUi { void HandleCommandL(TInt); };
struct CEikonEnv { CAppUi* EikAppUi(); RWsSession& WsSession(); const CFont* NormalFont(); };
struct CActive { enum { EPriorityIdle=-100, EPriorityLow=-20, EPriorityNormal=0 }; TBool IsActive() const; };
struct TCallBack { TCallBack(TInt(*)(void*),void*); };
struct CIdle : CActive { static CIdle* NewL(TInt); void Start(TCallBack); void Cancel(); };
struct TKeyEvent { TInt iScanCode; TInt iCode; TInt iModifiers; TInt iRepeats; };
enum TEventCode { EEventKeyDown, EEventKeyUp, EEventKey };
enum TKeyResponse { EKeyWasConsumed, EKeyWasNotConsumed };
enum { EStdKeyDevice1=1, EStdKeyBackspace, EStdKeyDevice3, EStdKeyEnter, EStdKeyLeftArrow, EStdKeyRightArrow, EStdKeyUpArrow, EStdKeyDownArrow, EStdKeyNkpAsterisk=200, EStdKeyHash, EStdKeyDevice0, EStdKeyApplication0, EStdKeyYes, EStdKeyNkp0=210, EStdKeyNkp9=219, EStdKeySpace=220, EStdKeyEscape, EStdKeyF1, EStdKeyForwardSlash, EStdKeyIncVolume=230, EStdKeyDecVolume=231, EKeyBackspace=0x0008, EKeyEscape=0x001b, EKeyDevice1=0xF801, EKeyIncVolume=0xF842, EKeyDecVolume=0xF843 };
#define EEikCmdExit 1
struct CCoeControl { CEikonEnv* iEikonEnv; virtual ~CCoeControl(){} void CreateWindowL(); RWindow& Window() const; void SetRect(const TRect&); TRect Rect() const { return TRect(); } void ActivateL(); CWindowGc& SystemGc() const; void DrawNow() const; virtual void Draw(const TRect&) const {} virtual TKeyResponse OfferKeyEventL(const TKeyEvent&, TEventCode){return EKeyWasNotConsumed;} };
