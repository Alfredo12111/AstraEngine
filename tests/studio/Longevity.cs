using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text.Json;
using System.Threading.Tasks;
using Astra.Data;
using Astra.Runtime;

namespace Astra.Tests;

internal static partial class Program
{
    private static async Task CheckStability(string[] args)
    {
        int Number(string key)
        {
            int index = Array.IndexOf(args, key);
            return index < 0 ? 0 : int.Parse(args[index + 1]);
        }
        // The parent test terminates only this helper process, which owns
        // an active, hidden renderer via a non-inheritable job handle.
        int marker = Array.IndexOf(args, "--child-owner");
        if (marker >= 0)
        {
            var target = new[] { orbit, winter, cavern }.Single(x => x.Id == args[marker + 2]);
            var live = await Play(Hidden(target));
            var markerFile = args[marker + 1];
            File.WriteAllText(markerFile + ".partial", live.Pid.ToString());
            File.Move(markerFile + ".partial", markerFile);
            await Task.Delay(45000);
            return;
        }
        if (args.Contains("--orphan"))
        {
            foreach (var target in new[] { orbit, winter, cavern })
            {
                var file = Path.Combine(store.Paths.Home, "owner-" + target.Id + ".txt");
                var launcher = new ProcessStartInfo("dotnet") { UseShellExecute = false, CreateNoWindow = true };
                foreach (string p in new[] { Assembly.GetExecutingAssembly().Location, root, scratch, "--child-owner", file, target.Id })
                    launcher.ArgumentList.Add(p);
                using var owner = Process.Start(launcher)!;
                int pid = 0;
                try
                {
                    await Wait(() => File.Exists(file) && int.TryParse(File.ReadAllText(file), out pid),
                        "Test owner for " + target.Title, 30);
                    Require(Alive(pid), "Helper did not own a running scene");
                }
                finally
                {
                    if (!owner.HasExited) owner.Kill(false);
                    await owner.WaitForExitAsync();
                }
                await Wait(() => !Alive(pid), "Orphaned child", 8);
                Say("Windows closed " + target.Title + " after unexpected owner exit");
            }
        }

        int cycles = Number("--cycles"), seconds = Number("--soak");
        if (cycles + seconds == 0) return;
        Require(cycles is >= 0 and <= 200 && seconds is >= 0 and <= 3600, "Test time out of range");
        var observations = new List<object>();
        var handleCounts = new List<int>();
        var startTimes = new List<double>();
        using var self = Process.GetCurrentProcess();
        void Record(Session session, string kind, double elapsed)
        {
            using var child = Process.GetProcessById(session.Pid);
            self.Refresh();
            observations.Add(new {
                scene = session.Plan.Id, kind, elapsed, session.FirstFrameMs,
                hostPrivate = self.PrivateMemorySize64, hostHandles = self.HandleCount,
                livePrivate = child.PrivateMemorySize64, liveWorking = child.WorkingSet64, liveHandles = child.HandleCount
            });
            handleCounts.Add(self.HandleCount);
        }
        for (int i = 0; i < cycles; ++i)
        {
            var scene = (i % 3) switch { 0 => orbit, 1 => winter, _ => cavern };
            var session = await Play(Hidden(scene));
            startTimes.Add(session.FirstFrameMs);
            Record(session, "cycle", 0);
            if (i % 4 == 0)
            {
                await renderer.Send("pause"); await Wait(() => session.Paused, "Pause in launch cycle");
                await renderer.Send("resume"); await Wait(() => !session.Paused, "Resume in launch cycle");
            }
            await renderer.Stop();
            Require(!Alive(session.Pid) && renderer.Current == null, "Incomplete session cleanup");
            if ((i + 1) % 10 == 0)
            {
                self.Refresh();
                int before = self.HandleCount;
                // Isolate retained OS resources from managed finalizers.
                GC.Collect(); GC.WaitForPendingFinalizers(); GC.Collect();
                self.Refresh();
                Say($"After {i+1} closed sessions / handles {before} -> {self.HandleCount} / private {self.PrivateMemorySize64 / 1048576.0:F2} MiB");
            }
        }
        if (cycles > 0)
        {
            Say($"{cycles} starts, median first frame {startTimes.Order().ElementAt(cycles/2):F0} ms, handles {handleCounts.First()} -> {handleCounts.Last()}");
            Store.Write(Path.Combine(scratch, "cycles.json"), observations);
            int settled = handleCounts[Math.Min(cycles - 1, 10)];
            Require(handleCounts.Last() <= settled + 24, "Growing handle count");
        }
        if (seconds > 0)
        {
            preferences.Fps = 18;
            preferences.WindowWidth = 1600;
            preferences.WindowHeight = 900;
            foreach (var scene in new[] { orbit, winter, cavern })
            {
                string report = Path.Combine(scratch, "soak-" + scene.Id + ".json");
                var plan = Hidden(scene);
                var session = await Play(plan with { Arguments = [.. plan.Arguments, "--report", report, "--overwrite"] });
                var timer = Stopwatch.StartNew();
                while (timer.Elapsed.TotalSeconds < seconds)
                {
                    Require(session.Active && Alive(session.Pid), "Scene exited during extended operation");
                    Record(session, "soak", timer.Elapsed.TotalSeconds);
                    await Task.Delay(Math.Clamp((int)(seconds * 1000 - timer.Elapsed.TotalMilliseconds), 1, 10000));
                }
                await renderer.Stop();
                Require(!Alive(session.Pid) && File.Exists(report), "Missing final report or child still active");
                var result = Store.Read<JsonElement>(report, 4 * 1024 * 1024);
                var points = result.GetProperty("checkpoints");
                Require(points.GetArrayLength() >= Math.Max(1, seconds / 30 - 1), "Missing time checkpoints");
                var allocations = points.EnumerateArray().Skip(1).Select(s => s.GetProperty("rendererBytes").GetInt64()).Distinct().ToArray();
                Require(allocations.Length <= 1, "Renderer allocation drift");
                Say($"{scene.Title} {seconds}s stable / {points.GetArrayLength()} samples / {allocations.FirstOrDefault()} device bytes");
            }
        }
        Store.Write(Path.Combine(scratch, "sessions.json"), observations);
    }
}
