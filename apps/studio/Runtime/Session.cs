using System.IO.Pipes;
using Microsoft.Win32.SafeHandles;
using Astra.Data;

namespace Astra.Runtime;

internal enum Phase { Loading, Running, Paused, Wallpaper, Exporting, Closing, Failed, Closed }

internal sealed record Outcome(RenderPlan Plan, bool Cancelled, string? Error, string? Wallpaper = null)
{
    public bool Success => !Cancelled && Error is null;
}

internal sealed class Session
{
    private readonly Store store;
    private readonly NamedPipeServerStream channel;
    private readonly NativeJob child;
    private readonly SemaphoreSlim sending = new(1, 1);
    private bool hello;
    private bool stopping;
    private bool completed;
    private string? error;
    private string? wallpaper;
    private bool acknowledged;
    private readonly Stopwatch clock = Stopwatch.StartNew();

    public event Action? Changed;
    public event Action<string>? Capture;
    public RenderPlan Plan { get; }
    public Task<Outcome> Completion { get; private set; } = null!;
    public Phase Phase { get; private set; } = Phase.Loading;
    public string Stage { get; private set; } = "Starting renderer";
    public string Device { get; private set; } = "";
    public string Host { get; private set; } = "";
    public string Camera { get; private set; }
    public string Power { get; private set; } = "";
    public bool Fullscreen { get; private set; }
    public bool Paused => Phase == Phase.Paused;
    public bool Active => Phase is Phase.Running or Phase.Wallpaper or Phase.Paused;
    public int Pid { get; }
    public long WorkingBytes => completed ? 0 : child.WorkingBytes;
    public double Fraction { get; private set; } = -1;
    public double FirstFrameMs { get; private set; }
    public string Status => Phase switch
    {
        Phase.Loading => Stage,
        Phase.Running => "Running", Phase.Paused => "Paused",
        Phase.Wallpaper => Power.Length > 0 ? Power : "Wallpaper active",
        Phase.Closing => "Closing", Phase.Exporting => Fraction < 0 ? "Exporting" : $"Exporting  {Fraction:P0}",
        Phase.Failed => "Failed", _ => "Available"
    };

    public Session(Store store, RenderPlan plan)
    {
        this.store = store;
        Plan = plan;
        Camera = plan.Camera;
        Fullscreen = plan.Fullscreen;
        string token = Guid.NewGuid().ToString("N");
        channel = new NamedPipeServerStream("Astra.Render." + token, PipeDirection.InOut, 1,
            PipeTransmissionMode.Byte, PipeOptions.Asynchronous | PipeOptions.CurrentUserOnly, 65536, 4096);
        try
        {
            child = new NativeJob(store.Paths.Engine, ["--studio-id", token, .. plan.Arguments],
                plan.Mode == Mode.Terminal, plan.HiddenConsole, plan.Mode == Mode.Install);
            Pid = child.Id;
        }
        catch { channel.Dispose(); throw; }
        store.Record($"{plan.Label} / {plan.Id} / started {Pid}");
    }

    public void Begin() => Completion = Run();
    public async Task Send(string message)
    {
        await sending.WaitAsync();
        try
        {
            if (completed || !hello || !channel.IsConnected || (stopping && message != "stop")) return;
            using var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(2));
            await channel.WriteAsync(Encoding.UTF8.GetBytes(message + "\n"), timeout.Token);
        }
        catch (Exception ex) when (ex is IOException or ObjectDisposedException or OperationCanceledException)
        {
            if (!stopping) store.Record($"Command {message} did not reach the window. {ex.Message}");
        }
        finally { sending.Release(); }
    }

    public async Task Stop()
    {
        if (completed) return;
        if (!stopping)
        {
            stopping = true;
            Phase = Phase.Closing;
            Changed?.Invoke();
            await Send("stop");
        }
        try { await Completion.WaitAsync(TimeSpan.FromSeconds(6)); }
        catch (TimeoutException)
        {
            store.Record($"Renderer {Pid} did not close in six seconds. Closing its job.");
            child.End();
        }
        await Completion;
    }

    private void Dispatch(JsonElement data)
    {
        string Text(string key) => data.GetProperty(key).GetString() ?? "";
        string type = Text("event");
        if (type != "hello" && !hello) throw new InvalidDataException("The renderer did not identify itself.");
        switch (type)
        {
            case "hello":
                Check.That(!hello && data.GetProperty("version").GetInt32() == 1 &&
                    data.GetProperty("pid").GetInt32() == Pid, "Unexpected renderer protocol.");
                hello = true;
                if (stopping) _ = Send("stop");
                if (Plan.Mode == Mode.Export) Phase = Phase.Exporting;
                if (Plan.Mode == Mode.Preview) Stage = "Rendering preview";
                if (Plan.Mode == Mode.Install) Stage = "Checking scene";
                break;
            case "stage": Stage = Text("detail"); break;
            case "device": Device = Text("detail"); store.Record(Device); break;
            case "host": Host = Text("detail"); store.Record($"Wallpaper host {Host}"); break;
            case "state":
                if (FirstFrameMs == 0) FirstFrameMs = Math.Max(clock.Elapsed.TotalMilliseconds, .001);
                Phase = data.GetProperty("paused").GetBoolean() ? Phase.Paused :
                    Plan.Mode == Mode.Wallpaper ? Phase.Wallpaper : Phase.Running;
                Fullscreen = data.GetProperty("fullscreen").GetBoolean();
                Camera = Text("camera"); Power = Text("power");
                break;
            case "progress":
                int total = data.GetProperty("total").GetInt32();
                int done = data.GetProperty("completed").GetInt32();
                Phase = Phase.Exporting;
                if (total > 0) Fraction = Math.Clamp((double)done / total, 0, 1);
                break;
            case "capture": Capture?.Invoke(Text("detail")); break;
            case "wallpaper": wallpaper = Text("detail"); break;
            case "error": error = Text("detail"); break;
            case "exit": acknowledged = true; break;
        }
        if (stopping) Phase = Phase.Closing;
        Changed?.Invoke();
    }

    [DllImport("kernel32.dll")] private static extern bool GetNamedPipeClientProcessId(SafePipeHandle pipe, out uint id);
    private async Task Receive(CancellationToken cancellation)
    {
        await channel.WaitForConnectionAsync(cancellation);
        Check.That(GetNamedPipeClientProcessId(channel.SafePipeHandle, out var peer) && peer == Pid,
            "The wrong process connected to the session.");
        using var stream = new StreamReader(channel, Encoding.UTF8, false, 4096, true);
        while (await stream.ReadLineAsync(cancellation) is { } line)
        {
            Check.That(line.Length <= 32768, "Invalid renderer event.");
            using var document = JsonDocument.Parse(line);
            Dispatch(document.RootElement);
        }
    }
    private async Task<Outcome> Run()
    {
        using var cancel = new CancellationTokenSource();
        Task receive = Receive(cancel.Token);
        try
        {
            var exit = child.Wait();
            var first = await Task.WhenAny(exit, receive, Task.Delay(15000, cancel.Token));
            if (first == receive) await receive;
            if (!hello && first != exit && !child.HasExited)
                throw new InvalidOperationException("The renderer did not connect. Extract the matching Windows package.");
            if (first != exit && first != receive)
            {
                var finished = await Task.WhenAny(exit, receive);
                if (finished == receive) await receive;
            }
            if (!exit.IsCompleted) await exit.WaitAsync(TimeSpan.FromSeconds(4));
            await receive.WaitAsync(TimeSpan.FromSeconds(3));
            if (!stopping && error is null && (child.ExitCode != 0 || !acknowledged))
                error = $"The renderer closed unexpectedly (0x{child.ExitCode:X8}). You can reopen the scene or try the CPU backend.";
        }
        catch (Exception e)
        {
            if (!stopping) error ??= "Renderer connection failed. " + e.Message;
            child.End();
            try { await child.Wait().WaitAsync(TimeSpan.FromSeconds(4)); } catch (Exception ex) { store.Record(ex.Message); }
        }
        finally
        {
            completed = true;
            await cancel.CancelAsync();
            channel.Dispose();
            child.Dispose();
            try { await receive; } catch (Exception ex) when (ex is not OutOfMemoryException) { store.Record(ex.Message); }
        }
        Phase = error is null || stopping ? Phase.Closed : Phase.Failed;
        store.Record($"{Plan.Label} / {Pid} / {(stopping ? "stopped" : error ?? "complete")} / {clock.Elapsed.TotalSeconds:F2}s");
        return new Outcome(Plan, stopping, stopping ? null : error, wallpaper);
    }
}

// All transitions are serialized on the UI context. The next child cannot
// acquire the GPU until the previous job has actually exited.
internal sealed class Renderer(Store store)
{
    public Session? Current { get; private set; }
    public event Action? Changed;
    public event Action<Outcome>? Ended;
    public event Action<string>? Capture;
    private readonly SemaphoreSlim transitions = new(1, 1);
    public bool Busy => transitions.CurrentCount == 0;
    private bool closing;
    public async Task<Session> Start(RenderPlan plan)
    {
        await transitions.WaitAsync();
        try
        {
            if (closing) throw new OperationCanceledException();
            if (Current is { } prior)
            {
                if (!prior.Completion.IsCompleted)
                {
                    if (prior.Plan.Mode is Mode.Export or Mode.Preview or Mode.Install)
                        throw new InvalidOperationException("Wait for the current job to finish or cancel it first.");
                    await prior.Stop();
                }
                Finish(prior, await prior.Completion);
            }
            if (closing) throw new OperationCanceledException();
            var session = new Session(store, plan);
            Current = session;
            session.Capture += message => Capture?.Invoke(message);
            session.Changed += () => { if (Current == session) Changed?.Invoke(); };
            session.Begin();
            _ = Observe(session);
            return session;
        }
        finally { transitions.Release(); Changed?.Invoke(); }
    }
    private async Task Observe(Session session)
    {
        Finish(session, await session.Completion);
    }
    private void Finish(Session session, Outcome result)
    {
        if (Current == session)
        {
            Current = null;
            Changed?.Invoke();
            Ended?.Invoke(result);
        }
    }
    public async Task Stop(bool exit = false)
    {
        if (exit) closing = true;
        await transitions.WaitAsync();
        try
        {
            if (Current is { } session)
            {
                await session.Stop();
                Finish(session, await session.Completion);
            }
        }
        finally { transitions.Release(); Changed?.Invoke(); }
    }
    public Task Send(string command) => Current?.Send(command) ?? Task.CompletedTask;
}
