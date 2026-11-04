import re

with open(r'G:\GitLocal\lzjGlobalVideo\frontend-vue-web\src\assets\style\variables.scss', 'r', encoding='utf-8') as f:
    content = f.read()

if '--font-brand' not in content:
    content = content.replace(
        "--font-body: 'Noto Sans SC', 'PingFang SC', 'Microsoft YaHei', system-ui, -apple-system, sans-serif;",
        "--font-body: 'Noto Sans SC', 'PingFang SC', 'Microsoft YaHei', system-ui, -apple-system, sans-serif;\n  --font-brand: 'Bricolage Grotesque', 'Noto Sans SC', 'PingFang SC', 'Microsoft YaHei', system-ui, -apple-system, sans-serif;"
    )

if '$font-brand' not in content:
    content = content.replace(
        '$font-body: var(--font-body);',
        '$font-body: var(--font-body);\n$font-brand: var(--font-brand);'
    )

with open(r'G:\GitLocal\lzjGlobalVideo\frontend-vue-web\src\assets\style\variables.scss', 'w', encoding='utf-8') as f:
    f.write(content)

print('variables.scss updated')
