using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Wwise;
using CUE4Parse.UE4.Wwise.Objects;
using CUE4Parse.UE4.Wwise.Objects.HIRC;
using CUE4Parse.UE4.Wwise.Objects.HIRC.Containers;

// The music of the menus: one piece for each page, which goes around for good, and a second layer that only sounds while a match is looked for.
sealed partial class Sounds {
    const string MenuMusic = "Play_Music_OutOfGame";
    // the page, and the end of the name of the event that sets the state it is heard in
    static readonly (string File, string State)[] Pages = [("home", "Home_Page_Latest"), ("career", "Home_Page_Career"), ("collection", "Collection"), ("store", "Home_Page_Store"), ("agents", "Contracts")];

    // music/<page>.music: "TRM1"; channels; rate; from where it goes around and how long it is, in samples of each channel; the sound.
    public static int Music(DefaultFileProvider game, string folder) {
        Directory.CreateDirectory(folder);
        var me = new Sounds(game);
        me.Event(MenuMusic);
        var all = me.Datum(WwiseFnv.GetHash(MenuMusic)) is HierarchyEvent e
            ? e.EventActionIds.Select(a => (me.Datum(a) as HierarchyEventAction)?.ReferencedId ?? 0).Select(me.Datum).OfType<HierarchyMusicSwitchContainer>().First() : null;
        if (all == null) return 1;
        var states = all.DecisionTree.Nodes.SelectMany(n => n.Children).ToDictionary(n => n.Key, n => n.AudioNodeId);
        uint Sets(string state) {
            var name = "Set_State_Music_" + state;
            me.Event(name);
            return ((HierarchyEvent)me.Datum(WwiseFnv.GetHash(name))!).EventActionIds.Select(me.Datum).OfType<HierarchyEventAction>()
                .Select(a => Newtonsoft.Json.Linq.JObject.FromObject(a.ActionData!)).Select(a => a.Value<uint?>("TargetStateId")).First(s => s != null)!.Value;
        }
        HierarchyMusicSegment Segment(string state) => (HierarchyMusicSegment)me.Datum(((HierarchyMusicRandomSequenceContainer)me.Datum(states[Sets(state)])!).ChildIds[0])!;
        var pages = Pages.Select(p => (p.File, Segment: Segment(p.State))).ToList();
        uint[] Of(HierarchyMusicSegment s) => [.. s.ChildIds.Select(me.Datum).OfType<HierarchyMusicTrack>().Select(t => t.Sources[0].SourceId)];
        // the one all of them have
        var shared = pages.Select(p => Of(p.Segment)).Aggregate((a, b) => [.. a.Intersect(b)]);
        var good = 0;
        void Save(string file, uint source, double until) {
            var (pcm, channels, rate) = WwiseVorbis.Read(me.Audio(source) ?? throw new InvalidDataException("no audio"));
            int length = pcm.Length / channels, turn = Math.Min((int)(until / 1000 * rate), length), tail = length - turn;
            // what still sounds when it starts again goes over the beginning, from the second time on
            var whole = new short[(turn + tail) * channels];
            Array.Copy(pcm, whole, turn * channels);
            // some files are cut before they are silent: the last moment of them fades, so that nothing clicks
            var fades = Math.Min(rate / 20, tail);
            for (var i = 0; i < tail * channels; i++) {
                var heard = Math.Min(1, (tail - i / channels) / (float)Math.Max(1, fades));
                whole[turn * channels + i] = (short)Math.Clamp(pcm[i] + pcm[turn * channels + i] * heard, short.MinValue, short.MaxValue);
            }
            var path = Path.Combine(folder, file + ".music");
            using (var w = new BinaryWriter(File.Create(path + ".tmp"))) {
                w.Write("TRM1"u8);
                foreach (var n in new[] { channels, rate, tail, turn + tail }) w.Write(n);
                w.Write(System.Runtime.InteropServices.MemoryMarshal.AsBytes<short>(whole));
            }
            File.Move(path + ".tmp", path, true);
            Log.Step("Music ready", $"{file}: goes around every {turn / (float)rate:0.0} s, with {tail / (float)rate:0.0} s of tail");
            good++;
        }
        // the first one comes last: when it is there, all of them are
        if (shared.Length > 0) Save("search", shared[0], pages[0].Segment.Markers[^1].Position);
        foreach (var (file, s) in Enumerable.Reverse(pages)) Save(file, Of(s).First(q => !shared.Contains(q)), s.Markers[^1].Position);
        return good == pages.Count + 1 ? 0 : 1;
    }
}
