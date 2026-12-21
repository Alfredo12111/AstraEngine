using System.IO.Pipes;
using System.Security.Principal;
using System.Windows;
using System.Windows.Threading;
using Astra.Data;
using Astra.Runtime;

namespace Astra;

public partial class App : Application
{
    private Mutex? owner;
    private Store? store;
    private readonly CancellationTokenSource stopping = new();
    private static readonly string Channel = $"Astra.Library.v2.{Process.GetCurrentProcess().SessionId}.{WindowsIdentity.GetCurrent().User?.Value}";
    private sealed record Reply(int ExitCode, string Text);

    protected override async void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);
        try
        {
            string? data = Environment.GetEnvironmentVariable("ASTRA_HOME");
            var paths = new Folders(string.IsNullOrWhiteSpace(data) ? null : data);
            store = new Store(paths);
            if (e.Args.Length == 1 && e.Args[0] == "--list")
            {
                var entries = await Task.Run(() => new Catalog(store).Discover());
                Output(JsonSerializer.Serialize(entries.Select(s => new { s.Id, s.Title, s.Subtitle, s.Data.Cameras }), Store.Json));
                Shutdown();
                return;
            }
            owner = new Mutex(true, @"Local\" + Channel, out bool first);
            if (!first)
            {
                owner.Dispose();
                owner = null;
                var result = await Forward(e.Args);
                Output(result.Text);
                Shutdown(result.ExitCode);
                return;
            }
            if (e.Args.Length == 1 && e.Args[0] is "--pause" or "--resume" or "--stop" or "--restart" or "--quit" or "--status")
            {
                Output("Astra is closed.");
                Shutdown(2);
                return;
            }
            bool minimized = e.Args.Contains("--minimized");
            var window = new MainWindow(store) { ExplicitStart = e.Args.Any(a => a != "--minimized") };
            MainWindow = window;
            if (minimized) window.WindowState = WindowState.Minimized;
            _ = Receive(window);
            window.Show();
            if (e.Args.Length != 0)
            {
                try { await window.Command(e.Args); }
                catch { await window.Finish(); throw; }
            }
        }
        catch (Exception ex)
        {
            store?.Record(ex.ToString());
            if (e.Args.Length > 0) Output(ex.Message);
            else MessageBox.Show("Astra could not open the library.\n\n" + ex.Message,
                "Astra", MessageBoxButton.OK, MessageBoxImage.Error);
            Shutdown(1);
        }
    }
    private static void Output(string value)
    {
        // WinExe has no console of its own, but callers may redirect stdout.
        if (value.Length == 0) return;
        try { using var output = Console.OpenStandardOutput(); output.Write(Encoding.UTF8.GetBytes(value + "\n")); }
        catch (IOException) { }
    }
    private static async Task Write<T>(Stream stream, T value, CancellationToken token)
    {
        var message = JsonSerializer.SerializeToUtf8Bytes(value);
        Check.That(message.Length <= 4096, "Command too long.");
        await stream.WriteAsync(BitConverter.GetBytes(message.Length), token);
        await stream.WriteAsync(message, token);
    }
    private static async Task<T> Read<T>(Stream stream, CancellationToken token) where T : class
    {
        var size = new byte[4];
        await stream.ReadExactlyAsync(size, token);
        int count = BitConverter.ToInt32(size);
        Check.That(count is >= 2 and <= 4096, "Invalid command size.");
        var content = new byte[count];
        await stream.ReadExactlyAsync(content, token);
        return JsonSerializer.Deserialize<T>(content) ?? throw new InvalidDataException("Invalid command.");
    }
    private static async Task<Reply> Forward(string[] args)
    {
        using var client = new NamedPipeClientStream(".", Channel, PipeDirection.InOut,
            PipeOptions.Asynchronous | PipeOptions.CurrentUserOnly, TokenImpersonationLevel.Identification);
        using var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(24));
        await client.ConnectAsync(timeout.Token);
        await Write(client, args, timeout.Token);
        return await Read<Reply>(client, timeout.Token);
    }
    private async Task Receive(MainWindow window)
    {
        while (!stopping.IsCancellationRequested)
        {
            try
            {
                using var server = new NamedPipeServerStream(Channel, PipeDirection.InOut, 1,
                    PipeTransmissionMode.Byte, PipeOptions.Asynchronous | PipeOptions.CurrentUserOnly);
                await server.WaitForConnectionAsync(stopping.Token);
                using var timeout = CancellationTokenSource.CreateLinkedTokenSource(stopping.Token);
                timeout.CancelAfter(5000);
                var args = await Read<string[]>(server, timeout.Token);
                if (args.All(a => a != null))
                {
                    // The inbound timeout covers the message only. A cold launch or
                    // a graceful stop can take longer than five seconds.
                    timeout.CancelAfter(Timeout.InfiniteTimeSpan);
                    Reply response;
                    try { response = new Reply(0, await window.Command(args)); }
                    catch (Exception error) { response = new Reply(1, error.Message); }
                    timeout.CancelAfter(3000);
                    await Write(server, response, timeout.Token);
                }
            }
            catch (Exception ex) when (!stopping.IsCancellationRequested)
            {
                store?.Record(ex.Message);
                await Task.Delay(250);
            }
            catch (Exception) when (stopping.IsCancellationRequested) { break; }
        }
    }
    protected override void OnExit(ExitEventArgs e)
    {
        stopping.Cancel();
        owner?.ReleaseMutex();
        owner?.Dispose();
        base.OnExit(e);
    }
}
