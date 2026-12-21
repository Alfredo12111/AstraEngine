using Microsoft.Win32.SafeHandles;
using System.ComponentModel;

namespace Astra.Runtime;

// Create suspended so no rendering, model decoding or encoder process can
// start before the kill-on-close lifetime boundary has been established.
internal sealed class NativeJob : IDisposable
{
    private SafeFileHandle job = new(IntPtr.Zero, true);
    private Process? process;
    public int Id => process!.Id;
    public int ExitCode => process!.ExitCode;
    public Task Wait() => process!.WaitForExitAsync();
    public bool HasExited => process?.HasExited ?? true;
    public long WorkingBytes => process is { HasExited: false } ? process.WorkingSet64 : 0;
    public void End() => job.Dispose();
    public void Dispose() { End(); process?.Dispose(); }

    internal static string Quote(string word)
    {
        if (word.Contains('\0')) throw new ArgumentException("A command argument contains a null character.");
        var result = new StringBuilder("\"");
        int slashes = 0;
        foreach (char ch in word)
        {
            if (ch == '\\') { ++slashes; continue; }
            if (ch == '"') result.Append('\\', slashes + 1);
            result.Append('\\', slashes).Append(ch);
            slashes = 0;
        }
        return result.Append('\\', 2 * slashes).Append('"').ToString();
    }

    public NativeJob(string exe, IEnumerable<string> args, bool terminal, bool hideConsole, bool importing)
    {
        if (!File.Exists(exe)) throw new FileNotFoundException("The renderer is missing. Extract the complete Astra package.", exe);
        var command = new StringBuilder(string.Join(' ', new[] { exe }.Concat(args).Select(Quote)));
        if (command.Length >= 32767) throw new ArgumentException("The Windows command line is too long.");
        job = CreateJobObjectW(IntPtr.Zero, null);
        try
        {
            Check(!job.IsInvalid, "Create rendering job");
            Limit limits = new();
            limits.Basic.Flags = 0x2000; // JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
            if (importing)
            {
                limits.Basic.Flags |= 0x100 | 0x8; // Process memory and number of children
                limits.ProcessLimit = (nuint)2048 * 1024 * 1024;
                limits.Basic.ActiveLimit = 1;
            }
            Check(SetInformationJobObject(job, 9, ref limits, (uint)Marshal.SizeOf<Limit>()), "Set rendering limits");
            Startup info = new() { Size = Marshal.SizeOf<Startup>() };
            if (hideConsole) { info.Flags = 1; info.Show = 0; }
            uint flags = 4u | (terminal ? 0x10u : 0x08000000u);
            Check(CreateProcessW(exe, command, IntPtr.Zero, IntPtr.Zero, false, flags,
                IntPtr.Zero, Path.GetDirectoryName(exe)!, ref info, out var child), "Start renderer");
            try
            {
                Check(AssignProcessToJobObject(job, child.Process), "Manage renderer lifetime");
                process = Process.GetProcessById(child.Id);
                _ = process.Handle;
                Check(ResumeThread(child.Thread) != uint.MaxValue, "Resume renderer");
            }
            catch { TerminateProcess(child.Process, 1); throw; }
            finally { CloseHandle(child.Thread); CloseHandle(child.Process); }
        }
        catch { Dispose(); throw; }
    }

    private static void Check(bool ok, string step)
    {
        if (!ok) throw new Win32Exception(Marshal.GetLastWin32Error(), step + " failed. " +
            new Win32Exception(Marshal.GetLastWin32Error()).Message);
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Startup
    {
        public int Size;
        public IntPtr Reserved, Desktop, Title;
        public uint X, Y, Width, Height, CharsX, CharsY, Fill, Flags;
        public ushort Show, Reserved2;
        public IntPtr Extension, In, Out, Error;
    }
    [StructLayout(LayoutKind.Sequential)]
    private struct Child { public IntPtr Process, Thread; public int Id, Tid; }
    [StructLayout(LayoutKind.Sequential)]
    private struct BasicLimit
    {
        public long Time, JobTime;
        public uint Flags;
        public nuint MinSet, MaxSet;
        public uint ActiveLimit;
        public nuint Affinity;
        public uint Priority, Class;
    }
    [StructLayout(LayoutKind.Sequential)]
    private struct Limit
    {
        public BasicLimit Basic;
        public ulong Read, Written, Other, ReadBytes, WrittenBytes, OtherBytes;
        public nuint ProcessLimit, JobLimit, PeakProcess, PeakJob;
    }
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern SafeFileHandle CreateJobObjectW(IntPtr security, string? name);
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool SetInformationJobObject(SafeFileHandle handle, int type, ref Limit data, uint size);
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool AssignProcessToJobObject(SafeFileHandle handle, IntPtr process);
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
    private static extern bool CreateProcessW(string path, StringBuilder args, IntPtr processAttributes,
        IntPtr threadAttributes, bool inherit, uint flags, IntPtr environment, string folder,
        ref Startup startup, out Child child);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern uint ResumeThread(IntPtr thread);
    [DllImport("kernel32.dll")] private static extern bool TerminateProcess(IntPtr process, uint exit);
    [DllImport("kernel32.dll")] private static extern bool CloseHandle(IntPtr handle);
}
