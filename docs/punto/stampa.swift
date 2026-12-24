// SPDX-License-Identifier: GPL-3.0-only
// PUNTO-1's manual: an HTML page to an A5 PDF on black, with macOS's own WebKit (manuale.py runs it).
//   stampa IN.html OUT.pdf TITLE...    prints the page each title is on; they become the PDF's outline
import AppKit
import PDFKit
import WebKit

let a = CommandLine.arguments, titles = Array(a.dropFirst(3)), paper = NSSize(width: 419.53, height: 595.28)
let side: CGFloat = 36, top: CGFloat = 40, bottom: CGFloat = 46
let raw = URL(fileURLWithPath: a[2] + ".raw")
func finish() {
    let src = PDFDocument(url: raw)!, data = NSMutableData()
    var box = CGRect(origin: .zero, size: paper)
    let c = CGContext(consumer: CGDataConsumer(data: data)!, mediaBox: &box, ["Title": "PUNTO-1, manuale", "Author": "Kir"] as CFDictionary)!
    for i in 0..<src.pageCount {
        c.beginPDFPage(nil)
        c.setFillColor(.black); c.fill(box)
        c.drawPDFPage(src.page(at: i)!.pageRef!)
        if i > 0 {
            NSGraphicsContext.current = NSGraphicsContext(cgContext: c, flipped: false)
            let f = NSFont.systemFont(ofSize: 7.5, weight: .semibold), n = NSAttributedString(string: "\(i + 1)", attributes: [.font: f, .foregroundColor: NSColor(white: 0.6, alpha: 1)])
            c.setFillColor(NSColor(red: 0xF4 / 255, green: 0xB7 / 255, blue: 0x1E / 255, alpha: 1).cgColor)
            // the Punto's dots: one a page, as far as we are
            for d in 0..<src.pageCount { let r: CGFloat = d <= i ? 2 : 0.6; c.fillEllipse(in: CGRect(x: side + 2 + CGFloat(d) * 7 - r, y: 25 - r, width: 2 * r, height: 2 * r)) }
            n.draw(at: NSPoint(x: paper.width - side - n.size().width, y: 20.5))
        }
        c.endPDFPage()
    }
    c.closePDF()
    let out = PDFDocument(data: data as Data)!, root = PDFOutline()
    for t in titles {
        for i in 2..<out.pageCount where (out.page(at: i)!.string ?? "").components(separatedBy: "\n").contains(where: { $0.trimmingCharacters(in: .whitespaces) == t }) {
            let o = PDFOutline(); o.label = t; o.destination = PDFDestination(page: out.page(at: i)!, at: NSPoint(x: 0, y: paper.height))
            root.insertChild(o, at: root.numberOfChildren); print("\(i + 1)\t\(t)"); break
        }
    }
    out.outlineRoot = root
    out.write(to: URL(fileURLWithPath: a[2]))
    try? FileManager.default.removeItem(at: raw)
    exit(0)
}
class Printer: NSObject, WKNavigationDelegate {
    func webView(_ w: WKWebView, didFinish n: WKNavigation!) {
        w.evaluateJavaScript("document.fonts.ready.then(() => 1); 1") { _, _ in DispatchQueue.main.asyncAfter(deadline: .now() + 0.8) { self.go(w) } }
    }
    func go(_ w: WKWebView) {
        let i = NSPrintInfo()
        i.paperSize = paper; i.topMargin = top; i.bottomMargin = bottom; i.leftMargin = side; i.rightMargin = side
        i.horizontalPagination = .fit; i.verticalPagination = .automatic; i.jobDisposition = .save
        i.dictionary()[NSPrintInfo.AttributeKey.jobSavingURL] = raw
        let o = w.printOperation(with: i)
        o.showsPrintPanel = false; o.showsProgressPanel = false
        o.view?.frame = NSRect(origin: .zero, size: paper)
        o.runModal(for: win, delegate: self, didRun: #selector(done(_:ok:ctx:)), contextInfo: nil)
    }
    @objc func done(_ o: NSPrintOperation, ok: Bool, ctx: UnsafeMutableRawPointer?) { if ok { finish() }; exit(1) }
}
let app = NSApplication.shared
app.setActivationPolicy(.prohibited)
let conf = WKWebViewConfiguration()
conf.websiteDataStore = .nonPersistent()
let view = WKWebView(frame: NSRect(origin: .zero, size: paper), configuration: conf), printer = Printer()
let win = NSWindow(contentRect: view.frame, styleMask: [.borderless], backing: .buffered, defer: false)
win.contentView = view
view.navigationDelegate = printer
view.loadFileURL(URL(fileURLWithPath: a[1]), allowingReadAccessTo: URL(fileURLWithPath: "/"))
DispatchQueue.main.asyncAfter(deadline: .now() + 30) { FileHandle.standardError.write("stampa: too long\n".data(using: .utf8)!); exit(4) }
app.run()
