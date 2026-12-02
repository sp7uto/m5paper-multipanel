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

# Reproduce the flag pattern found in a real EPUB2 without copying any book text.
# Set flags in both local and central headers; actual method/data/CRC stay intact.
import struct
def with_flags(source, target, flags, mismatch=False):
    data=bytearray((root/source).read_bytes())
    with zipfile.ZipFile(root/source) as z:
        at=z.start_dir
        for item in z.infolist():
            assert struct.unpack_from("<I",data,at)[0]==0x02014b50
            assert struct.unpack_from("<I",data,item.header_offset)[0]==0x04034b50
            struct.pack_into("<H",data,at+8,flags)
            struct.pack_into("<H",data,item.header_offset+6,flags ^ (0x10 if mismatch else 0))
            nl,xl,cl=struct.unpack_from("<HHH",data,at+28)
            at+=46+nl+xl+cl
    (root/target).write_bytes(data)
make("epub2-original.epub",package=opf.replace('version="3.0"','version="2.0"'))
with_flags("epub2-original.epub","epub2-flags0816.epub",0x0816)
with_flags("epub2-original.epub","flag-mismatch.epub",0x0816,True)
with_flags("epub2-original.epub","flag-encrypted.epub",0x0817)
with_flags("epub2-original.epub","flag-patched.epub",0x0836)
with_flags("epub2-original.epub","flag-strong-encryption.epub",0x0856)
with_flags("bad-crc.epub","flags-bad-crc.epub",0x0816)
# EPUB2 NCX navigation must still work with the same ZIP compatibility flags.
with_flags("ncx.epub","ncx-flags0816.epub",0x0816)

# Cover fixtures use a genuine 1x1 PNG with binary NULs.
import zlib
def chunk(kind, payload):
    return struct.pack(">I",len(payload))+kind+payload+struct.pack(">I",zlib.crc32(kind+payload)&0xffffffff)
png=b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",1,1,8,0,0,0,0))+chunk(b"IDAT",zlib.compress(b"\0\x80"))+chunk(b"IEND",b"")
for name in ("cover3","cover2","cover-missing","cover-external","cover-duplicate","cover-invalid","cover-large","cover-crc"):
    href="https://example.org/cover.png" if name=="cover-external" else "Images/cover.png"
    props="" if name=="cover2" else ' properties="cover-image"'
    item='<item id="cover" href="'+href+'" media-type="image/png"'+props+'/>'
    if name=="cover-duplicate":item+='<item id="other" href="Images/cover.png" media-type="image/png" properties="cover-image"/>'
    package=opf.replace("</manifest>",item+"</manifest>")
    if name=="cover2":package=package.replace("<manifest>",'<metadata><meta name="cover" content="cover"/></metadata><manifest>').replace('version="3.0"','version="2.0"')
    with zipfile.ZipFile(root/(name+".epub"),"w",compression=zipfile.ZIP_DEFLATED) as z:
        z.writestr("mimetype","application/epub+zip",compress_type=zipfile.ZIP_STORED)
        z.writestr("META-INF/container.xml",container)
        z.writestr("OEBPS/package.opf",package)
        z.writestr("OEBPS/Text/a chapter.xhtml",first)
        z.writestr("OEBPS/Text/b.xhtml",second)
        if name!="cover-missing":z.writestr("OEBPS/Images/cover.png",b"not an image" if name=="cover-invalid" else png+b"x"*524288 if name=="cover-large" else png,compress_type=zipfile.ZIP_STORED)
    if name=="cover-crc":
        file=root/(name+".epub")
        data=bytearray(file.read_bytes())
        at=data.index(png);data[at+20]^=1
        file.write_bytes(data)
