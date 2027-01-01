// What the game asks macOS for, because this Wine has no Media Engine: the sound of a video, its images, and the window that chooses a file.
// Started by src/engine/video/mac_media.cpp, through media.sh, with the port where the game waits. It ends when the game hangs up.
//
// Everything is little endian. The game sends a letter, the size of a path and the path, and then:
//   s  sound   <- int32 status, uint32 rate, double seconds, uint64 frames, and the frames: 16 bits, left and right
//   v  images  <- int32 status, uint32 width, uint32 height, double seconds; then, for each double it sends (a second of the video, or -1 for the
//                 next one) <- int32 status, double second, and the image in BGRA
//   p  choose  <- uint32 size and the path; nothing chosen is an empty one
// status: 1 here it is, 0 there is none (no sound, no image, the end), -1 it could not be read
import AppKit
import AVFoundation

guard CommandLine.arguments.count == 2, let port = UInt16(CommandLine.arguments[1]) else { exit(2) }
signal(SIGPIPE, SIG_IGN)
let line = socket(AF_INET, SOCK_STREAM, 0)
var place = sockaddr_in()
place.sin_family = sa_family_t(AF_INET)
place.sin_port = port.bigEndian
place.sin_addr.s_addr = inet_addr("127.0.0.1")
let met = withUnsafePointer(to: &place) {
    $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { connect(line, $0, socklen_t(MemoryLayout<sockaddr_in>.size)) }
}
guard met == 0 else { exit(3) }

func send(_ from: UnsafeRawPointer, _ size: Int) {
    var at = 0
    while at < size {
        let n = write(line, from + at, size - at)
        if n <= 0 { exit(0) }  // the game hung up
        at += n
    }
}
func send<T: BitwiseCopyable>(_ value: T) { withUnsafeBytes(of: value) { send($0.baseAddress!, $0.count) } }
func receive(_ size: Int) -> [UInt8] {
    var all = [UInt8](repeating: 0, count: size), at = 0
    while at < size {
        let n = all.withUnsafeMutableBytes { read(line, $0.baseAddress! + at, size - at) }
        if n <= 0 { exit(0) }
        at += n
    }
    return all
}
func receive<T: BitwiseCopyable>(_ type: T.Type) -> T { receive(MemoryLayout<T>.size).withUnsafeBytes { $0.loadUnaligned(as: type) } }

func sendSound(_ asset: AVURLAsset) {
    let rate = 48000
    func none(_ status: Int32) {
        send(status); send(UInt32(0)); send(0.0); send(UInt64(0))
    }
    let tracks = asset.tracks(withMediaType: .audio)
    guard let track = tracks.first else { return none(asset.tracks.isEmpty ? -1 : 0) }
    guard let reader = try? AVAssetReader(asset: asset) else { return none(-1) }
    // the mix, and not the track, leaves out what the encoder added at the start
    let output = AVAssetReaderAudioMixOutput(audioTracks: [track], audioSettings: [AVFormatIDKey: kAudioFormatLinearPCM, AVSampleRateKey: rate,
        AVNumberOfChannelsKey: 2, AVLinearPCMBitDepthKey: 16, AVLinearPCMIsFloatKey: false, AVLinearPCMIsBigEndianKey: false, AVLinearPCMIsNonInterleaved: false])
    reader.add(output)
    guard reader.startReading() else { return none(-1) }
    var pcm = Data()
    while let sample = output.copyNextSampleBuffer() {
        guard let block = CMSampleBufferGetDataBuffer(sample) else { continue }
        let start = Int((CMSampleBufferGetOutputPresentationTimeStamp(sample).seconds * Double(rate)).rounded()) * 4
        if start > pcm.count { pcm.append(Data(count: start - pcm.count)) }  // it begins after the image
        let size = CMBlockBufferGetDataLength(block), old = pcm.count
        pcm.count += size
        pcm.withUnsafeMutableBytes { _ = CMBlockBufferCopyDataBytes(block, atOffset: 0, dataLength: size, destination: $0.baseAddress! + old) }
    }
    guard reader.status == .completed, !pcm.isEmpty else { return none(-1) }
    send(Int32(1)); send(UInt32(rate)); send(Double(pcm.count / 4) / Double(rate)); send(UInt64(pcm.count / 4))
    pcm.withUnsafeBytes { send($0.baseAddress!, $0.count) }
}

func sendImages(_ asset: AVURLAsset) {
    guard let track = asset.tracks(withMediaType: .video).first, track.naturalSize.width > 0, track.naturalSize.height > 0 else {
        send(Int32(asset.tracks.isEmpty ? -1 : 0)); send(UInt32(0)); send(UInt32(0)); send(0.0)
        return
    }
    // a video on a wall of the game does not need more than this
    let size = track.naturalSize, less = min(1, 1280 / size.width, 1280 / size.height)
    let width = Int(size.width * less) & ~1, height = Int(size.height * less) & ~1
    let wanted: [String: Any] = [kCVPixelBufferPixelFormatTypeKey as String: kCVPixelFormatType_32BGRA,
        kCVPixelBufferWidthKey as String: width, kCVPixelBufferHeightKey as String: height]
    send(Int32(1)); send(UInt32(width)); send(UInt32(height)); send(asset.duration.seconds)
    var reader: AVAssetReader?, output: AVAssetReaderTrackOutput?
    while true {
        let second = receive(Double.self)
        if second >= 0 || reader == nil {
            reader?.cancelReading()
            reader = try? AVAssetReader(asset: asset)
            let fresh = AVAssetReaderTrackOutput(track: track, outputSettings: wanted)
            fresh.alwaysCopiesSampleData = false
            reader?.add(fresh)
            reader?.timeRange = CMTimeRange(start: CMTime(seconds: max(0, second), preferredTimescale: 90000), duration: .positiveInfinity)
            reader?.startReading()
            output = fresh
        }
        autoreleasepool {
            var image: CVPixelBuffer?, at = 0.0
            while reader?.status == .reading, image == nil, let sample = output?.copyNextSampleBuffer() {
                image = CMSampleBufferGetImageBuffer(sample)
                at = CMSampleBufferGetOutputPresentationTimeStamp(sample).seconds
            }
            guard let image else {
                send(Int32(reader?.status == .completed ? 0 : -1)); send(0.0)
                return
            }
            CVPixelBufferLockBaseAddress(image, .readOnly)
            send(Int32(1)); send(at)
            let base = CVPixelBufferGetBaseAddress(image)!, row = CVPixelBufferGetBytesPerRow(image)
            if row == width * 4 { send(base, row * height) }
            else { for y in 0..<height { send(base + y * row, width * 4) } }
            CVPixelBufferUnlockBaseAddress(image, .readOnly)
        }
    }
}

func sendChoice() {
    let app = NSApplication.shared
    app.setActivationPolicy(.accessory)
    let panel = NSOpenPanel()
    panel.message = "Choose the video of the song"
    panel.allowedContentTypes = [.movie, .video]
    panel.collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary]
    DispatchQueue.global().async {  // the game closed meanwhile
        var one: UInt8 = 0
        _ = read(line, &one, 1)
        exit(0)
    }
    app.activate(ignoringOtherApps: true)
    panel.begin { answer in
        let path = answer == .OK ? panel.url?.path ?? "" : ""
        send(UInt32(path.utf8.count))
        Array(path.utf8).withUnsafeBytes { if let b = $0.baseAddress { send(b, $0.count) } }
        shutdown(line, SHUT_WR)  // and the thread above ends when the game has it
    }
    panel.level = .screenSaver  // over the game, which covers the whole screen. Only after it opens: opening gives it a level of its own
    app.run()
}

let what = receive(1)[0]
let path = String(decoding: receive(Int(receive(UInt32.self))), as: UTF8.self)
// an attachment or a download may have any extension
let asset = { AVURLAsset(url: URL(fileURLWithPath: path), options: [AVURLAssetPreferPreciseDurationAndTimingKey: true]) }
switch what {
case UInt8(ascii: "s"): sendSound(asset())
case UInt8(ascii: "v"): sendImages(asset())
case UInt8(ascii: "p"): sendChoice()
default: exit(2)
}
// what was sent has to arrive before this ends
shutdown(line, SHUT_WR)
var last: UInt8 = 0
_ = read(line, &last, 1)
