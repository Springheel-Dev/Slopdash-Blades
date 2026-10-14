// A test trainer for SlopDash's trainer support - not a real trainer: a
// system DLL in the form Aurora's trainers take (its "aurora" resource is
// aurora.json), whose exports only record what they're given, so loading a
// trainer can be checked end to end without anyone's trainer. tools/xbauto.py
// reads the record (g_record, by its address in build/SlopTestTrainer.map).
//
//   export 2: BOOL Init(DWORD tag, DWORD cheats, DWORD reserved) - Aurora passes
//             the tag 'AUOA' and the switched-on cheats' mask; TRUE: running
//   export 3: void Abort(DWORD tag) - called when Init said no, before unloading
#include <xtl.h>

struct Record
{
    DWORD magic;                // "STTR" once the DLL has started
    DWORD initCalls, tag, cheats, reserved;
    DWORD abortCalls;
};

extern "C" volatile Record g_record = { 0 };

extern "C" BOOL TrainerInit(DWORD tag, DWORD cheats, DWORD reserved)
{
    g_record.initCalls++;
    g_record.tag = tag;
    g_record.cheats = cheats;
    g_record.reserved = reserved;
    return tag == 0x41554F41;   // 'AUOA'
}

extern "C" void TrainerAbort(DWORD tag)
{
    (void)tag;
    g_record.abortCalls++;
}

BOOL APIENTRY DllMain(HANDLE, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
        g_record.magic = 0x53545452;    // "STTR"
    return TRUE;
}
