using CUE4Parse.UE4.Wwise;
using CUE4Parse.UE4.Wwise.Objects;
using CUE4Parse.UE4.Wwise.Objects.HIRC;
using CUE4Parse.UE4.Wwise.Objects.HIRC.Containers;
using Newtonsoft.Json;

// Study: the music of an event, with its segments, their marks and which state of the game each one is of.
sealed partial class Sounds {
    public void MusicTree(string evt) {
        Event(evt);
        void Show(uint id, int level) {
            var m = new string(' ', level * 2);
            switch (Datum(id)) {
                case HierarchyEvent e: foreach (var a in e.EventActionIds) Show(a, level + 1); break;
                case HierarchyEventAction a: Show(a.ReferencedId, level + 1); break;
                case HierarchyMusicSwitchContainer s:
                    Console.WriteLine($"{m}SWITCH {id} args {JsonConvert.SerializeObject(s.Arguments)} tree {JsonConvert.SerializeObject(s.DecisionTree)}");
                    foreach (var c in s.ChildIds) Show(c, level + 1);
                    break;
                case HierarchyMusicRandomSequenceContainer s:
                    Console.WriteLine($"{m}LIST {id} {JsonConvert.SerializeObject(s.Playlist)}");
                    foreach (var c in s.ChildIds) Show(c, level + 1);
                    break;
                case HierarchyMusicSegment s:
                    Console.WriteLine($"{m}SEGMENT {id} lasts {s.Duration:0} marks {JsonConvert.SerializeObject(s.Markers)}");
                    foreach (var c in s.ChildIds) Show(c, level + 1);
                    break;
                case HierarchyMusicTrack t:
                    Console.WriteLine($"{m}TRACK {id} {t.MusicTrackType} sources {string.Join(" ", t.Sources.Select(q => q.SourceId))} clips {JsonConvert.SerializeObject(t.Playlist)} db {Sum(t)}");
                    break;
                case var o: Console.WriteLine($"{m}{o?.GetType().Name} {id}"); break;
            }
        }
        string Sum(HierarchyMusicTrack t) => string.Join(" ", t.BaseParams.PropBundle.Props.Select(q => $"{q.Id}={q.Value.f32:0.##}"));
        Show(WwiseFnv.GetHash(evt), 0);
    }
}
