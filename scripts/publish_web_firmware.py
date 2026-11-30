#!/usr/bin/env python3
"""Publish only app images from successful owner-repository CI, without executing artifacts."""
import hashlib,json,os,pathlib,re,subprocess,sys,tempfile
repo=os.environ["GITHUB_REPOSITORY"]
assert repo=="sp7uto/m5paper-multipanel"
out=pathlib.Path(sys.argv[1])
out.mkdir(parents=True,exist_ok=True)
known={
 46325914725:("v0.5.3.4","a0f683ce1338b52e1605521c4428a318a0387e70","26dfe9109bb2d65439dc192efa52d571eac8c7a43c40246c664df639f3a454f1","stable"),
 46342824997:("v0.6.0","ec30c4d80cded33b99e994578e397edda30e3660","b603b8b87335112a29300b8371ab13ba22b87ea23b6c2d7cf7fdfb6c911b268f","rejected"),
 46346029993:("v0.6.1","d92c58f69613fb6598c8ece0c5af731cdf1d2aea","e2caf65a93f835d1b005ce7b79c4678eb5dd05a3ec1531c7ba84b688fc7fbcab","test"),
 46347360732:("v0.6.2","60798ea57bc02ccdb38484d984fc5727babf0740","55832bef8e3309a6cfe0e51ad6fcabc4ff868dde7c28ee90eb9e78084d8ed82f","test"),
}
def api(path):
 return json.loads(subprocess.check_output(["gh","api",path]))
def sha(b): return hashlib.sha256(b).hexdigest()
event=json.loads(pathlib.Path(os.environ["GITHUB_EVENT_PATH"]).read_text())
ids=[int(event["workflow_run"]["id"])] if "workflow_run" in event else list(known)
published=[]
for rid in ids:
 r=api(f"repos/{repo}/actions/runs/{rid}")
 assert r["conclusion"]=="success" and r["name"]=="M5Paper UI preview validation"
 assert r["head_repository"]["full_name"]==repo and r["event"] in ("push","workflow_dispatch")
 assert r["head_branch"] in ("main","meteo-v0.6.0"),"Branch not authorized for publication"
 commit=r["head_sha"]
 assert re.fullmatch("[0-9a-f]{40}",commit)
 artifacts=api(f"repos/{repo}/actions/runs/{rid}/artifacts?per_page=100")["artifacts"]
 options=[a for a in artifacts if re.fullmatch(r"m5paper-v[0-9]+(?:\.[0-9]+){2,3}-app",a["name"]) and not a["expired"]]
 assert len(options)==1,"Expected exactly one application artifact"
 a=options[0]; version=a["name"][8:-4]; name=f"multipanel-{version}-app.bin"
 assert re.fullmatch(r"v[0-9]+(?:\.[0-9]+){2,3}",version)
 with tempfile.TemporaryDirectory() as td:
  subprocess.run(["gh","run","download",str(rid),"--repo",repo,"--name",a["name"],"--dir",td],check=True)
  p=pathlib.Path(td)
  b=(p/name).read_bytes(); table=(p/"partitions.bin").read_bytes()
  assert 4096<=len(b)<=0x640000 and len(b)%4==0 and b[0]==0xe9 and b[12:14]==b"\0\0"
  assert sha(table)=="bd0f7954aca2ef7d925ee21aaa1f3dc8822d1d6ce5cbbd26a135e5886bfff6ce"
  manifest={line.split()[1]:line.split()[0] for line in (p/"SHA256SUMS.txt").read_text().splitlines() if len(line.split())==2}
  assert manifest[name]==sha(b) and manifest["partitions.bin"]==sha(table)
  channel="test"
  if rid in known:
   v,c,h,channel=known[rid]
   assert (version,commit,sha(b))==(v,c,h),"Historical artifact identity mismatch"
  key=f"{version}-{rid}"
  dest=out/"builds"/key
  dest.mkdir(parents=True,exist_ok=True)
  (dest/"firmware.bin").write_bytes(b)
  rec={"id":key,"device":"m5paper-v1.1","version":version,"sourceCommit":commit,"runId":rid,"channel":channel,"bytes":len(b),"sha256":sha(b),"md5":hashlib.md5(b).hexdigest(),"sampleSha256":sha(b[:4096]),"path":f"builds/{key}/firmware.bin","appOffset":65536,"partitionSha256":sha(table),"buildValidated":True}
  (dest/"report.json").write_text(json.dumps(rec,indent=2)+"\n")
  published.append(rec)
  print(f"PUBLISH {key} {rec['sha256']} {rec['bytes']} {channel}")
(out/"new-records.json").write_text(json.dumps(published,indent=2)+"\n")
