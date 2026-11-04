const fs = require("fs");
const path = require("path");

const distDir = path.resolve(__dirname, "../dist/build/mp-weixin");

if (!fs.existsSync(distDir)) {
  console.warn("[post-build] dist/build/mp-weixin not found");
  process.exit(0);
}

let fixCount = 0;

function fixMount() {
  const appJsPath = path.join(distDir, "app.js");
  if (!fs.existsSync(appJsPath)) return;

  let content = fs.readFileSync(appJsPath, "utf-8");
  const before = content;

  // 原始代码模式: }X().app.mount("#app"),exports.createApp=X;
  // 或: ,X().app.mount("#app"),exports.createApp=X;
  // 将 ",mount调用," 替换为 ";try{mount调用}catch(e){...};"
  content = content.replace(
    /([;,])?(\w+)\(\)\.app\.mount\("#app"\)(,)?/g,
    function(match, prefix, varName, suffix) {
      // 如果前面已经是 ; 或开头位置，就不用再加
      const needPrefix = (prefix === "," || prefix === undefined) ? ";" : "";
      return `${needPrefix}try{${varName}().app.mount("#app")}catch(e){console.warn("[uni] mount error:",e&&e.message)};`;
    }
  );

  if (content !== before) {
    fs.writeFileSync(appJsPath, content);
    console.log("[post-build] Wrapped mount('#app') with try-catch in app.js");
    fixCount++;
  }
}

function walkDir(dir) {
  const files = fs.readdirSync(dir);
  for (const file of files) {
    const fullPath = path.join(dir, file);
    const stat = fs.statSync(fullPath);
    if (stat.isDirectory()) {
      walkDir(fullPath);
    } else if (file.endsWith(".js")) {
      fixLazyComponents(fullPath);
    }
  }
}

function fixLazyComponents(filePath) {
  let content = fs.readFileSync(filePath, "utf-8");
  const before = content;

  content = content.replace(
    /const\s+(\w+)\s*=\s*\(\)\s*=>\s*["']([^"']+\.js)["']/g,
    (match, varName, modulePath) => {
      return `const ${varName} = require("${modulePath}")`;
    }
  );

  content = content.replace(
    /(\w+)=(\(\)\s*=>\s*["'][^"']+\.js["'])/g,
    (match, varName, lazyFn) => {
      const pathMatch = lazyFn.match(/["']([^"']+\.js)["']/);
      if (pathMatch) {
        return `${varName}=require("${pathMatch[1]}")`;
      }
      return match;
    }
  );

  if (content !== before) {
    fs.writeFileSync(filePath, content);
    const relative = path.relative(distDir, filePath);
    console.log(`[post-build] Patched lazy loader: ${relative}`);
    fixCount++;
  }
}

function fixVendorVm() {
  const vendorPath = path.join(distDir, "common", "vendor.js");
  if (!fs.existsSync(vendorPath)) return;

  let content = fs.readFileSync(vendorPath, "utf-8");
  const before = content;

  content = content.replace(
    /function pc\(\)\{const e=Ks\(\);return e\|\|getApp\(\)\.\$vm\}/g,
    'function pc(){const e=Ks();if(e)return e;try{const a=getApp();return a&&a.$vm}catch(e){return null}}'
  );

  content = content.replace(
    /function dc\(e,t\)\{const n=pc\(\);cc&&lc===n\|\|\(lc=n,cc=n\.\$createComponent\);/g,
    'function dc(e,t){const n=pc();if(!n)return null;cc&&lc===n||(lc=n,cc=n.$createComponent);'
  );

  if (content !== before) {
    fs.writeFileSync(vendorPath, content);
    console.log("[post-build] Patched vendor.js: pc() null-safety for $vm");
    fixCount++;
  }
}

fixMount();
walkDir(distDir);

console.log(`[post-build] Done. Applied ${fixCount} fix(es).`);
