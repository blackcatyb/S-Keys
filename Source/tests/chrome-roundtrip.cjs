// Run from the project root after Run-Roundtrip.ps1 with Playwright and Chrome.
const {chromium}=require('playwright');
const fs=require('node:fs');
const assert=require('node:assert/strict');
(async()=>{
 const data=fs.readFileSync('tmp/build/roundtrip.tsv','utf8').replace(/\n$/,'');
 assert.equal(data.split('\n').length,5000);
 const browser=await chromium.launch({executablePath:'C:/Program Files/Google/Chrome/Application/chrome.exe',headless:true,args:['--disable-background-networking','--disable-extensions']});
 try{
   const page=await browser.newPage();
   await page.setContent('<textarea aria-label="S-Keys QA"></textarea>');
   const field=page.getByRole('textbox');
   await field.fill(data);
   assert.equal(await field.inputValue(),data);
   console.log('Chrome textarea 5000/5000 lines, all spaces and tabs preserved.');
 }finally{await browser.close()}
})().catch(e=>{console.error(e.message.slice(0,200));process.exitCode=1});
