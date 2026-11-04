const fs = require('fs');
const path = 'src/assets/style/variables.scss';
const content = fs.readFileSync(path, 'utf8');
const lines = content.split('\n');
const fixed = [];

for (let line of lines) {
  if (line.includes('-display:')) line = line.replace('-display:', '$font-display:');
  else if (line.includes('-body:')) line = line.replace('-body:', '$font-body:');
  else if (line.includes('-brand:')) line = line.replace('-brand:', '$font-brand:');
  else if (line.includes('-orange:')) line = line.replace('-orange:', '$brand-orange:');
  else if (line.includes('-purple-strong:')) line = line.replace('-purple-strong:', '$brand-purple-strong:');
  else if (line.includes('-grad-brand-soft:')) line = line.replace('-grad-brand-soft:', '$grad-brand-soft:');
  else if (line.includes('-1:')) line = line.replace('-1:', '$space-1:');
  else if (line.includes('-2:')) line = line.replace('-2:', '$space-2:');
  else if (line.includes('-3:')) line = line.replace('-3:', '$space-3:');
  else if (line.includes('-4:')) line = line.replace('-4:', '$space-4:');
  else if (line.includes('-5:')) line = line.replace('-5:', '$space-5:');
  else if (line.includes('-6:')) line = line.replace('-6:', '$space-6:');
  else if (line.includes('-8:')) line = line.replace('-8:', '$space-8:');
  else if (line.includes('-10:')) line = line.replace('-10:', '$space-10:');
  else if (line.includes('-12:')) line = line.replace('-12:', '$space-12:');
  else if (line.includes('-14:')) line = line.replace('-14:', '$space-14:');
  else if (line.includes('-16:')) line = line.replace('-16:', '$space-16:');
  else if (line.includes('--height: 64px')) line = '  --header-height: 64px;';
  else if (line.includes('--height: 84px')) line = '  --player-height: 84px;';
  else if (line.includes('-sm:')) line = line.replace('-sm:', '$radius-sm:');
  else if (line.includes('-md:')) line = line.replace('-md:', '$radius-md:');
  else if (line.includes('-lg:')) line = line.replace('-lg:', '$radius-lg:');
  else if (line.includes('-xl:')) line = line.replace('-xl:', '$radius-xl:');
  else if (line.includes('-pill:')) line = line.replace('-pill:', '$radius-pill:');
  else if (line.includes('-glass:')) line = line.replace('-glass:', '$blur-glass:');
  else if (line.includes('--out:')) line = '  --ease-out: cubic-bezier(0.22, 0.61, 0.36, 1);';
  else if (line.includes('--fast:')) line = '  --dur-fast: 0.16s;';
  else if (line.includes('--base:')) line = '  --dur-base: 0.28s;';
  else if (line.includes('-out:')) line = line.replace('-out:', '$ease-out:');
  else if (line.includes('-fast:')) line = line.replace('-fast:', '$dur-fast:');
  else if (line.includes('-base:')) line = line.replace('-base:', '$dur-base:');
  else if (line.includes('blur(-glass)')) line = line.replace('blur(-glass)', 'blur($blur-glass)');
  else if (line.includes('border-radius: -lg')) line = line.replace('border-radius: -lg', 'border-radius: $radius-lg');
  else if (line.includes('background: -brand')) line = line.replace('background: -brand', 'background: $grad-brand');
  fixed.push(line);
}

fs.writeFileSync(path, fixed.join('\n'), 'utf8');
console.log('done');
