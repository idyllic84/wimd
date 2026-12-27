# wimd · Markdown 阅读器

wimd 支持 **粗体文字**、*斜体*、~~删除线~~ 和 `inline code`。

> 这是引用。Try selecting and copying text.

[跳到代码](#code) · [阅读说明](../README.md#mermaid) · [跳到清单](#checklist)

## Table · 表格

| 内容 | 渲染方式 | 列数 | 说明 |
| :--- | :---: | ---: | :--- |
| **Markdown** | RichEdit | 4 | 原生表格，支持单元格内自动换行。 |
| **Mermaid** | 本地渲染 | 4 | 支持流程图和时序图。 |
| 空单元格 | | 12 | 转义竖线：A\|B |

## Mermaid · 流程图与时序图

```mermaid
flowchart LR
    A[打开文件] --> B{包含图表?}
    B -->|是| C[本地渲染]
    B -->|否| D[阅读]
    C --> D
```

```mermaid
sequenceDiagram
    participant Reader
    participant Renderer
    Reader->>Renderer: Mermaid source
    Renderer-->>Reader: PNG
```

## Checklist

- [x] 打开中文路径
- [ ] 试试查找和跳转
  - Nested item

1. First
2. Second

## 行内符号

Input $\rightarrow$ Process $\Rightarrow$ Output

$\alpha$ $\leq$ $\beta$ · $\infty$ · $\Omega$

原文示例：`$\rightarrow$` · $\frac{1}{2}$ · $\unknown$ · $5 and $10

## Code

```cpp
// $\rightarrow$
if (ready) {
    print("C:\\docs");
}
```

Escaping: `{\b literal}` &amp; Unicode: 你好 🌍

[返回开头](#wimd-markdown-阅读器) · [Example link](https://example.org)
