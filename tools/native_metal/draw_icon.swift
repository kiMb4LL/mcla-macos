import AppKit
let output = CommandLine.arguments[1]
let image = NSImage(size: NSSize(width:1024,height:1024))
image.lockFocus()
let rect = NSRect(x:0,y:0,width:1024,height:1024)
NSColor(calibratedRed:0.025,green:0.035,blue:0.09,alpha:1).setFill()
NSBezierPath(roundedRect:rect.insetBy(dx:20,dy:20),xRadius:205,yRadius:205).fill()
let clip = NSBezierPath(roundedRect:rect.insetBy(dx:26,dy:26),xRadius:200,yRadius:200)
clip.addClip()
NSGradient(colors:[NSColor(calibratedRed:0.08,green:0.14,blue:0.31,alpha:1),NSColor(calibratedRed:0.015,green:0.025,blue:0.07,alpha:1)])!.draw(in:rect,angle:90)
let horizon = NSBezierPath()
horizon.move(to:NSPoint(x:0,y:405));horizon.line(to:NSPoint(x:1024,y:405))
NSColor(calibratedRed:0.16,green:0.78,blue:0.95,alpha:0.45).setStroke();horizon.lineWidth=3;horizon.stroke()
let road = NSBezierPath()
road.move(to:NSPoint(x:100,y:0));road.line(to:NSPoint(x:440,y:420));road.line(to:NSPoint(x:584,y:420));road.line(to:NSPoint(x:924,y:0));road.close()
NSColor(calibratedWhite:0.025,alpha:1).setFill();road.fill()
for points in [[NSPoint(x:100,y:0),NSPoint(x:440,y:420)],[NSPoint(x:924,y:0),NSPoint(x:584,y:420)]] {
 let line=NSBezierPath();line.move(to:points[0]);line.line(to:points[1]);line.lineWidth=10
 NSColor(calibratedRed:0.16,green:0.87,blue:0.98,alpha:1).setStroke();line.stroke()
}
for (y,h,w) in [(25.0,90.0,20.0),(160.0,65.0,13.0),(265.0,42.0,8.0),(340.0,25.0,5.0)] {
 NSColor(calibratedWhite:0.9,alpha:0.9).setFill();NSBezierPath(rect:NSRect(x:512-w/2,y:y,width:w,height:h)).fill()
}
let title="MCLA" as NSString
let attrs:[NSAttributedString.Key:Any]=[.font:NSFont.systemFont(ofSize:176,weight:.heavy),.foregroundColor:NSColor.white,.kern: -6]
let size=title.size(withAttributes:attrs);title.draw(at:NSPoint(x:(1024-size.width)/2,y:510),withAttributes:attrs)
let subtitle="M E T A L   •   B E T A" as NSString
let small:[NSAttributedString.Key:Any]=[.font:NSFont.systemFont(ofSize:29,weight:.semibold),.foregroundColor:NSColor(calibratedRed:0.3,green:0.85,blue:1,alpha:1)]
let ss=subtitle.size(withAttributes:small);subtitle.draw(at:NSPoint(x:(1024-ss.width)/2,y:475),withAttributes:small)
image.unlockFocus()
let bitmap=NSBitmapImageRep(data:image.tiffRepresentation!)!
try bitmap.representation(using:.png,properties:[:])!.write(to:URL(fileURLWithPath:output))
