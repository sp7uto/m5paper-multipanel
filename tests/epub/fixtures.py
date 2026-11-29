from pathlib import Path
import zipfile
root=Path("epub-fixtures")
root.mkdir(exist_ok=True)
container='<container xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="OEBPS/package.opf" media-type="application/oebps-package+xml"/></rootfiles></container>'
opf='<package xmlns="http://www.idpf.org/2007/opf" version="3.0"><manifest><item id="b" href="Text/b.xhtml" media-type="application/xhtml+xml"/><item id="a" href="Text/a%20chapter.xhtml" media-type="application/xhtml+xml"/></manifest><spine><itemref idref="a"/><itemref idref="b"/></spine></package>'
first='<html xmlns="http://www.w3.org/1999/xhtml"><head><title>INVISIBLE</title></head><body><h1>Pierwszy</h1><p>Zażółć <em>gęślą</em> jaźń &amp; &#x141;ódź.</p><p>A<br/>B</p><script>INVISIBLE</script></body></html>'
second='<html><body><h1>Drugi</h1><p>Koniec.</p></body></html>'
def make(name, package=opf, chapter=first, encrypted=False):
    with zipfile.ZipFile(root/name,"w",compression=zipfile.ZIP_DEFLATED) as z:
        z.writestr("mimetype","application/epub+zip",compress_type=zipfile.ZIP_STORED)
        z.writestr("META-INF/container.xml",container)
        z.writestr("OEBPS/package.opf",package)
        z.writestr("OEBPS/Text/b.xhtml",second)
        z.writestr("OEBPS/Text/a chapter.xhtml",chapter)
        if encrypted:z.writestr("META-INF/encryption.xml","<encryption/>")
make("ok.epub")
make("drm.epub",encrypted=True)
make("bad-path.epub",package=opf.replace("Text/a%20chapter.xhtml","../../outside.xhtml"))
make("bad-xhtml.epub",chapter=first.replace("</p>","</div>",1))
make("oversize.epub",chapter="<html><body><p>"+("x"*524288)+"</p></body></html>")
data=bytearray((root/"ok.epub").read_bytes())
# Break stored mimetype payload while keeping directory CRC.
at=data.index(b"application/epub+zip");data[at]^=1
(root/"bad-crc.epub").write_bytes(data)
(root/"truncated.epub").write_bytes(data[:-20])

# EPUB3 NAV and EPUB2 NCX fixtures, nested targets, cross-file and same-file links.
nav='<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops"><body><nav epub:type="toc"><ol><li><a href="Text/a%20chapter.xhtml#start">Pierwszy</a><ol><li><a href="Text/a%20chapter.xhtml#sub">Sekcja</a></li></ol></li><li><a href="Text/b.xhtml#note">Drugi</a></li></ol></nav></body></html>'
ncx='<ncx><navMap><navPoint id="a"><navLabel><text>Pierwszy</text></navLabel><content src="Text/a%20chapter.xhtml#start"/><navPoint id="sub"><navLabel><text>Sekcja</text></navLabel><content src="Text/a%20chapter.xhtml#sub"/></navPoint></navPoint><navPoint id="b"><navLabel><text>Drugi</text></navLabel><content src="Text/b.xhtml#note"/></navPoint></navMap></ncx>'
for kind in ("nav","ncx"):
    with zipfile.ZipFile(root/(kind+".epub"),"w",compression=zipfile.ZIP_DEFLATED) as z:
        z.writestr("mimetype","application/epub+zip",compress_type=zipfile.ZIP_STORED)
        z.writestr("META-INF/container.xml",container)
        extra='<item id="nav" href="nav.xhtml" properties="nav" media-type="application/xhtml+xml"/>' if kind=="nav" else '<item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/>'
        z.writestr("OEBPS/package.opf",opf.replace("</manifest>",extra+"</manifest>").replace("<spine>",'<spine toc="ncx">' if kind=="ncx" else "<spine>"))
        z.writestr("OEBPS/Text/a chapter.xhtml",'<html><body><h1 id="start">Pierwszy</h1><p id="sub">Sekcja <a href="b.xhtml#note">[1]</a>.</p><p><a href="#start">Powrot</a> <a href="https://example.org">External</a></p></body></html>')
        z.writestr("OEBPS/Text/b.xhtml",'<html><body><h1>Drugi</h1><p id="note">Przypis <a href="a%20chapter.xhtml#sub">Wroc</a>.</p></body></html>')
        z.writestr("OEBPS/nav.xhtml" if kind=="nav" else "OEBPS/toc.ncx",nav if kind=="nav" else ncx)
