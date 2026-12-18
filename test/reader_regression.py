#!/usr/bin/env python3
"""Run from the root of adamzenith/inx with Python 3, c++ and Node.js."""
from pathlib import Path
import tempfile, subprocess
source=Path('src/activity/reader/TxtReaderActivity.cpp').read_text()
def run(*args):
    subprocess.run(args,check=True)
with tempfile.TemporaryDirectory() as d:
    p=Path(d)
    sdk=Path("open-x4-sdk/libs/hardware/InputManager")
    (p/'Arduino.h').write_text(r'''#pragma once
#include <cstdint>
constexpr int INPUT=0, INPUT_PULLUP=1, ADC_11db=0, LOW=0;
inline void pinMode(int,int){}
inline void analogSetAttenuation(int){}
inline int digitalRead(int){return 1;}
inline int adc=4095;
inline unsigned long t=0;
inline int analogRead(int pin){return pin==1?adc:4095;}
inline unsigned long millis(){return t;}
''')
    (p/'freertos').mkdir()
    (p/'freertos/FreeRTOS.h').write_text('#pragma once\n')
    (p/'freertos/semphr.h').write_text(r'''#pragma once
using SemaphoreHandle_t = void*;
constexpr int pdTRUE = 1;
constexpr unsigned long portMAX_DELAY = ~0ul;
inline SemaphoreHandle_t xSemaphoreCreateMutex(){return nullptr;}
inline int xSemaphoreTake(SemaphoreHandle_t,unsigned long){return pdTRUE;}
inline int xSemaphoreGive(SemaphoreHandle_t){return pdTRUE;}
''')
    (p/'input.cpp').write_text(r'''#include "InputManager.h"
#include <cstdio>
#include <cassert>
void run(int taps,int duration){
 InputManager m;
 for(t=0;t<1100;t+=4){
 adc=(t>=20 && t<20+duration)||(taps==2 && t>=160 && t<220)?400:4095;
 m.poll();
 }
 for(int i=0;i<taps;i++) {
   m.update();
   assert(m.wasPressed(3) && m.wasReleased(3) && !m.isPressed(3));
   assert(m.getHeldTime()==duration);
 }
 m.update();
 assert(!m.wasAnyPressed() && !m.wasAnyReleased());
}
int main(){run(1,60);run(2,60);run(1,800);}
''')
    (p/'txt.h').write_text(r'''#include <cstdio>
#include <cassert>
#include <string>
#include <vector>
#include <cstring>
#include <cstdlib>
struct { template<typename... T> void printf(T...){} } Serial;
int millis(){return 0;}
struct File {
 std::string s;
 size_t getFileSize(){return s.size();}
 bool readContent(uint8_t*b,size_t p,size_t n){memcpy(b,s.data()+p,n);return true;}
} file1,*txt=&file1;
struct {struct {
 size_t calls=0,bytes=0;
 int getWidth(int,const char* s){++calls;auto n=strlen(s);bytes+=n;return n;}
} text;} renderer;
int cachedFontId=0,viewportWidth=40,linesPerPage=20;
struct TxtReaderActivity {bool loadPageAtOffset(size_t,std::vector<std::string>&,size_t&);};
''')
    (p/'end.cpp').write_text(r'''int main(){
for(int n:{1024,4096,8192}){
file1.s.assign(n,'x');
std::vector<std::string> lines;
size_t next=0;
renderer.text={};
TxtReaderActivity().loadPageAtOffset(0,lines,next);
assert(next==800 && renderer.text.calls<250 && renderer.text.bytes<12000);
printf("%d bytes, consumed %zu: %zu width calls, %zu bytes measured\n",n,next,renderer.text.calls,renderer.text.bytes);
}
viewportWidth=1;
file1.s="å界x";
std::vector<std::string> lines;
size_t next=0;
assert(TxtReaderActivity().loadPageAtOffset(0,lines,next));
assert(lines.size()==3 && lines[0]=="å" && lines[1]=="界" && lines[2]=="x");
}
''')
    run('c++','-std=c++17','-I'+d,'-I'+str(sdk/'include'),p/'input.cpp',sdk/'src/InputManager.cpp','-o',p/'buttons')
    run(p/'buttons')
    constants=[line for line in source.splitlines() if line.startswith(('constexpr int emptyLinesPerTextLine','constexpr size_t CHUNK_SIZE'))]
    method=source[source.index('bool TxtReaderActivity::loadPageAtOffset'):source.index('void TxtReaderActivity::renderScreen')]
    (p/'wrap.cpp').write_text('#include "txt.h"\n'+'\n'.join(constants)+'\n'+method+'\n#include "end.cpp"\n')
    run('c++','-std=c++17','-O2',p/'wrap.cpp','-o',p/'wrap')
    run(p/'wrap')
    (p/'state.cpp').write_text(r'''
#include "src/activity/reader/Epub/ReaderPageIndex.h"
#include "src/system/ReplaceFile.h"
#include <cassert>
#include <map>
struct Files {
  std::map<std::string,int> data{{"book",1},{"part",2}};
  std::string fail;
  bool exists(const char* path) {return data.count(path);}
  bool rename(const char* a,const char* b) {
    if (fail==a || !exists(a) || exists(b)) return false;
    data[b]=data[a]; data.erase(a); return true;
  }
  void remove(const char* p) {data.erase(p);}
};
int main(){
  assert(readerPageIndex(80,100,50)==40);
  assert(readerPageIndex(0,100,50)==0);
  assert(readerPageIndex(20,50,100)==40);
  assert(readerPageIndex(UINT16_MAX,100,50)==49);
  assert(readerPageIndex(9,10,1)==0);
  Files f;
  f.fail="part";
  assert(!commitReplacement(f,"part","book") && f.data.at("book")==1);
  f.fail="book";
  assert(!commitReplacement(f,"part","book") && f.data.at("book")==1);
  f.fail="";
  f.data["book.inx-backup"]=3;
  assert(!commitReplacement(f,"part","book") && f.data.at("book.inx-backup")==3);
  f.remove("book.inx-backup");
  assert(commitReplacement(f,"part","book") && f.data.at("book")==2 && f.data.size()==1);
}
''')
    run('c++','-std=c++17','-I.',p/'state.cpp','-o',p/'state')
    run(p/'state')
    js=Path('data/js/files_page.js').read_text()
    (p/'upload.cjs').write_text(r'''
const assert=require("node:assert/strict");
let status=400, receipt="500", posts=0, failed;
class FormData {append(){}}
class XMLHttpRequest {
  upload={};
  open(){}
  getResponseHeader(){return receipt;}
  send(){this.status=status; posts++; this.onloadend()}
}
const document={getElementById(){return {}}};
const setTimeout=()=>0, clearTimeout=()=>{}, hydrate=async()=>{}, setUploadStatus=()=>{};
function showToast(message,err){failed=err}
'''+js[js.index('const UPLOAD_ATTEMPTS'):js.index('function getSelectedItems')]+r'''
sleep=async()=>{};
async function upload(){await uploadFiles([{name:'existing.epub',size:500}],'/')}
(async()=>{
  await upload();assert.equal(failed,true);assert.equal(posts,1);
  status=500;await upload();assert.equal(failed,true);assert.equal(posts,4);
  status=200;receipt="499";await upload();assert.equal(failed,true);
  receipt="500";await upload();assert.equal(failed,false);
})().catch(e=>{console.error(e);process.exitCode=1});
''')
    run('node',p/'upload.cjs')
    print("Reader and upload regressions passed")
