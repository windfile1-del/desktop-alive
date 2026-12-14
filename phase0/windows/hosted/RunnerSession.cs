using System;
using System.Runtime.InteropServices;

// Query the current session and thread only. Do not open or switch desktops.
public static class RunnerSession
{
    [DllImport("wtsapi32.dll", ExactSpelling = true)]
    static extern bool WTSQuerySessionInformationW(IntPtr server, int session, int kind,
                                                    out IntPtr buffer, out int size);
    [DllImport("wtsapi32.dll")]
    static extern void WTSFreeMemory(IntPtr buffer);
    [DllImport("kernel32.dll")]
    static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")]
    static extern IntPtr GetThreadDesktop(uint thread);
    [DllImport("user32.dll", ExactSpelling = true)]
    static extern bool GetUserObjectInformationW(IntPtr obj, int kind, out int value,
                                                  int length, out int required);

    public static string Check()
    {
        const int WTS_CURRENT_SESSION = -1, WTSConnectState = 8, WTSActive = 0, UOI_IO = 6;
        if (!Environment.UserInteractive) return "noninteractive";
        using (var p = System.Diagnostics.Process.GetCurrentProcess())
            if (p.SessionId <= 0) return "session-zero";
        IntPtr state;
        int bytes;
        if (!WTSQuerySessionInformationW(IntPtr.Zero, WTS_CURRENT_SESSION, WTSConnectState,
                                         out state, out bytes)) return "session-unknown";
        try
        {
            if (state == IntPtr.Zero || bytes != sizeof(int) || Marshal.ReadInt32(state) != WTSActive)
                return "session-inactive";
        }
        finally { if (state != IntPtr.Zero) WTSFreeMemory(state); }

        IntPtr desktop = GetThreadDesktop(GetCurrentThreadId()); // borrowed, not closed
        int active;
        if (desktop == IntPtr.Zero ||
            !GetUserObjectInformationW(desktop, UOI_IO, out active, sizeof(int), out bytes) || active == 0)
            return "input-desktop-unavailable";
        return "available";
    }
}
