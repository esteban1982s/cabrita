// svg2icns: convierte un SVG en un iconset de macOS (todos los tamaños) y un PNG grande.
// Uso: swift svg2icns.swift entrada.svg carpeta.iconset salida-1024.png
import AppKit
let args = CommandLine.arguments
guard args.count >= 4, let img = NSImage(contentsOfFile: args[1]) else { print("no pude leer el SVG"); exit(1) }
let out = args[2]
try? FileManager.default.createDirectory(atPath: out, withIntermediateDirectories: true)
func render(_ px: Int) -> Data {
    let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: px, pixelsHigh: px, bitsPerSample: 8,
                               samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
                               colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)
    NSGraphicsContext.current?.imageInterpolation = .high
    img.draw(in: NSRect(x: 0, y: 0, width: px, height: px))
    NSGraphicsContext.restoreGraphicsState()
    return rep.representation(using: .png, properties: [:])!
}
for s in [16, 32, 128, 256, 512] {
    try! render(s).write(to: URL(fileURLWithPath: "\(out)/icon_\(s)x\(s).png"))
    try! render(s * 2).write(to: URL(fileURLWithPath: "\(out)/icon_\(s)x\(s)@2x.png"))
}
try! render(1024).write(to: URL(fileURLWithPath: args[3]))
print("ok")
