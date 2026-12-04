marked.setOptions({ gfm: true, breaks: false });

// --- math protection: stash formulas before marked, restore after ---
function protectMath(md) {
  var store = [];
  var stash = function(s) { return "\uE000MATH" + (store.push(s) - 1) + "\uE001"; };
  md = md.replace(/\$\$([\s\S]+?)\$\$/g, function(_, m) { return stash("$$" + m + "$$"); });
  md = md.replace(/\$([^$\n]+?)\$/g,   function(_, m) { return stash("$" + m + "$"); });
  return { md: md, store: store };
}

// The text of a formula that comes from an HTML table arrives already
// escaped («&lt;»): escaping it again would put «&amp;lt;» into the
// formula, and KaTeX would not parse it. A raw «&» that is not the
// start of an entity becomes «&amp;» — the same rule the DOM follows.
function escapeMathText(text) {
  return text
    .replace(/&(?!(?:[a-zA-Z][a-zA-Z0-9]*|#\d+|#x[0-9a-fA-F]+);)/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;");
}

function restoreMath(html, store) {
  // The formula goes back into the HTML after the sanitizer: a raw «<» in it
  // would be read as the start of a tag and the tail of the formula would be
  // lost. The characters stay text — KaTeX reads them back from the DOM.
  return html.replace(/\uE000MATH(\d+)\uE001/g, function(_, i) {
    return escapeMathText(store[+i]);
  });
}

window.render = function (md, opts) {
  opts = opts || {};
  var r = document.documentElement.style;
  if (opts.dark) {
    document.body.style.background = opts.bg || "#1e1e1e";
    document.body.style.color = opts.fg || "#e0e0e0";
    r.setProperty("--border", "#444");
    r.setProperty("--th-bg", "rgba(255,255,255,0.08)");
    r.setProperty("--code-bg", "rgba(255,255,255,0.08)");
    r.setProperty("--muted", "#999");
  } else {
    document.body.style.background = opts.bg || "#ffffff";
    document.body.style.color = opts.fg || "#1a1a1a";
    r.setProperty("--border", "#ccc");
    r.setProperty("--th-bg", "rgba(0,0,0,0.05)");
    r.setProperty("--code-bg", "rgba(0,0,0,0.05)");
    r.setProperty("--muted", "#888");
  }

  var el = document.getElementById("content");

  // protect → render MD → sanitize → restore → sanitize → render KaTeX
  var p = protectMath(md || "");
  var html = marked.parse(p.md, { breaks: !!opts.breaks });
  html = DOMPurify.sanitize(html, { USE_PROFILES: { html: true, svg: true, mathml: true } });
  html = restoreMath(html, p.store);
  html = DOMPurify.sanitize(html, { USE_PROFILES: { html: true, svg: true, mathml: true } });
  el.innerHTML = html;

  renderMathInElement(el, {
    delimiters: [
      { left: "$$", right: "$$", display: true },
      { left: "\\[", right: "\\]", display: true },
      { left: "$",  right: "$",  display: false },
      { left: "\\(", right: "\\)", display: false }
    ],
    throwOnError: false
  });
};
