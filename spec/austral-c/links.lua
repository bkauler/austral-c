-- Make the sources' links work in a single page. The original was a web site,
-- with links such as /spec/modules#unsafe-modules.
function Link(l)
  l.target = l.target:gsub('^/spec/[%w-]+#', '#')
  return l
end
-- GitHub makes its own names for headings, so give spec.md the ones we use.
function Header(h)
  if FORMAT:match('gfm') and h.identifier ~= '' then
    return { pandoc.RawBlock('html', '<a id="' .. h.identifier .. '"></a>'), h }
  end
end
