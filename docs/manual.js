// Genera docs/manual.pdf desde docs/manual.html. Necesita Playwright.
const { chromium } = require('playwright'), path = require('path');
(async () => {
  const b = await chromium.launch(), p = await b.newPage();
  await p.goto('file://' + path.join(__dirname, 'manual.html')); await p.evaluate(() => document.fonts.ready);
  await p.pdf({ path: path.join(__dirname, 'manual.pdf'), preferCSSPageSize: true, printBackground: true, displayHeaderFooter: true, headerTemplate: '<span></span>',
    footerTemplate: '<div style="width:100%;text-align:center;font:7pt Arial;color:#56606a"><span class="pageNumber"></span></div>' });
  await b.close();
})();
