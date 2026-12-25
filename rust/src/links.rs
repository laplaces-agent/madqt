use std::ops::Range;

use pulldown_cmark::{CowStr, Event, LinkType, Tag, TagEnd};

/// Turns plain `http://` and `https://` addresses in running text into links,
/// as GitHub does, and points the section part of wiki links (`[[Page#My
/// Section]]`) at the matching heading id.
///
/// `source` is the markdown the events were parsed from, and each event comes
/// with its byte range in it. Addresses are read from the source because the
/// parsed text may differ: smart punctuation turns `--` into a dash.
pub fn resolve_links<'a>(
    source: &str,
    events: impl Iterator<Item = (Event<'a>, Range<usize>)>,
) -> Vec<Event<'a>> {
    let mut out = Vec::new();
    // Adjacent text events: the parser splits text at every special character.
    let mut run: Vec<(CowStr<'a>, Range<usize>)> = Vec::new();
    // Inside these, text must stay as it is: links can't nest.
    let mut opaque_depth = 0usize;
    let mut in_html_link = false;

    for (event, range) in events {
        if let Event::Text(text) = event {
            if opaque_depth > 0 || in_html_link {
                out.push(Event::Text(text));
                continue;
            }
            if run.last().is_some_and(|(_, last)| last.end != range.start) {
                flush(source, &mut run, &mut out);
            }
            run.push((text, range));
            continue;
        }

        flush(source, &mut run, &mut out);
        match &event {
            Event::Start(
                Tag::Link { .. } | Tag::Image { .. } | Tag::CodeBlock(_) | Tag::MetadataBlock(_),
            ) => opaque_depth += 1,
            Event::End(
                TagEnd::Link | TagEnd::Image | TagEnd::CodeBlock | TagEnd::MetadataBlock(_),
            ) => opaque_depth = opaque_depth.saturating_sub(1),
            Event::Html(html) | Event::InlineHtml(html) => {
                in_html_link = html_link_open_after(html, in_html_link);
            }
            _ => {}
        }
        out.push(match event {
            Event::Start(Tag::Link {
                link_type: link_type @ LinkType::WikiLink { .. },
                dest_url,
                title,
                id,
            }) => Event::Start(Tag::Link {
                link_type,
                dest_url: wiki_destination(dest_url),
                title,
                id,
            }),
            other => other,
        });
    }
    flush(source, &mut run, &mut out);
    out
}

// Wiki links name a section by its heading text, not by its id.
fn wiki_destination(destination: CowStr<'_>) -> CowStr<'_> {
    match destination.split_once('#') {
        Some((page, section)) if !section.is_empty() => {
            format!("{page}#{}", crate::slugify(section)).into()
        }
        _ => destination,
    }
}

// Whether an `<a>` element is open once `html` has been read.
fn html_link_open_after(html: &str, open: bool) -> bool {
    let html = html.to_ascii_lowercase();
    let last_open = html
        .match_indices("<a")
        .filter(|(at, _)| {
            html[at + 2..]
                .chars()
                .next()
                .is_some_and(|c| c.is_whitespace() || c == '>')
        })
        .map(|(at, _)| at)
        .last();
    match (last_open, html.rfind("</a")) {
        (None, None) => open,
        (opened, closed) => opened > closed,
    }
}

fn flush<'a>(source: &str, run: &mut Vec<(CowStr<'a>, Range<usize>)>, out: &mut Vec<Event<'a>>) {
    let Some(start) = run.first().map(|(_, range)| range.start) else {
        return;
    };
    let end = run[run.len() - 1].1.end;
    let mut urls = find_urls(source, start..end).into_iter().peekable();
    let mut address = String::new();

    for (text, range) in run.drain(..) {
        let raw = &source[range.clone()];
        // Only text that matches the source can be cut at a source offset;
        // replaced punctuation and entities are a single unit.
        let verbatim = *raw == *text;
        let mut at = range.start;

        while let Some(url) = urls.peek().cloned() {
            if url.start >= range.end {
                break;
            }
            if at < url.start {
                if !verbatim {
                    break;
                }
                out.push(Event::Text(source[at..url.start].to_string().into()));
                at = url.start;
            }
            let stop = url.end.min(range.end);
            if raw.starts_with('&') && !verbatim {
                address.push_str(&text);
            } else {
                address.push_str(&source[at..stop]);
            }
            at = stop;
            if at < url.end {
                break;
            }
            let url: CowStr = std::mem::take(&mut address).into();
            out.push(Event::Start(Tag::Link {
                link_type: LinkType::Autolink,
                dest_url: url.clone(),
                title: "".into(),
                id: "".into(),
            }));
            out.push(Event::Text(url));
            out.push(Event::End(TagEnd::Link));
            urls.next();
        }

        if at == range.start {
            out.push(Event::Text(text));
        } else if at < range.end && verbatim {
            out.push(Event::Text(source[at..range.end].to_string().into()));
        }
    }
}

// Follows the boundaries of GitHub's extended autolinks.
fn find_urls(source: &str, range: Range<usize>) -> Vec<Range<usize>> {
    let mut urls = Vec::new();
    let mut from = range.start;
    while let Some(found) = source[from..range.end].find("http") {
        let start = from + found;
        from = start + "http".len();

        let rest = &source[start..range.end];
        let Some(host) = rest
            .strip_prefix("https://")
            .or_else(|| rest.strip_prefix("http://"))
        else {
            continue;
        };
        let preceded_by_word = source[range.start..start]
            .chars()
            .next_back()
            .is_some_and(char::is_alphanumeric);
        if preceded_by_word || !host.starts_with(|c: char| c.is_alphanumeric() || c == '[') {
            continue;
        }

        let length = rest
            .find(|c: char| c.is_whitespace() || c == '<')
            .unwrap_or(rest.len());
        let end = start + trim_url(&rest[..length]).len();
        urls.push(start..end);
        from = end;
    }
    urls
}

// Drops punctuation that belongs to the sentence rather than the address.
fn trim_url(mut url: &str) -> &str {
    loop {
        let trimmed = url.trim_end_matches(['?', '!', '.', ',', ':', '*', '_', '~', '\'', '"', ';']);
        let unbalanced = trimmed.ends_with(')')
            && trimmed.matches(')').count() > trimmed.matches('(').count();
        let trimmed = if unbalanced {
            &trimmed[..trimmed.len() - 1]
        } else {
            trimmed
        };
        if trimmed.len() == url.len() {
            return url;
        }
        url = trimmed;
    }
}

#[cfg(test)]
mod tests {
    use crate::render_markdown_to_html;

    fn link(url: &str) -> String {
        format!("<a href=\"{url}\">{url}</a>")
    }

    #[test]
    fn plain_addresses_become_links() {
        let html = render_markdown_to_html(
            "See https://example.com/a_b--c, (http://localhost:80/x_(y)) or **https://b.example**.",
        );
        assert!(html.contains(&format!("See {}, (", link("https://example.com/a_b--c"))), "{html}");
        assert!(html.contains(&format!("({}) or", link("http://localhost:80/x_(y)"))), "{html}");
        assert!(html.contains(&format!("<strong>{}</strong>.", link("https://b.example"))), "{html}");
    }

    #[test]
    fn entities_in_plain_addresses_are_decoded_once() {
        for source in ["https://e.org/?a=1&b=2 end", "https://e.org/?a=1&amp;b=2 end"] {
            let html = render_markdown_to_html(source);
            assert!(html.contains("href=\"https://e.org/?a=1&amp;b=2\""), "{html}");
            assert!(html.contains("</a> end"), "{html}");
        }
    }

    #[test]
    fn addresses_in_links_and_code_are_left_alone() {
        for source in [
            "[https://e.org](https://e.org/x)",
            "<https://e.org>",
            "<a href=\"https://e.org\">https://e.org</a>",
        ] {
            let html = render_markdown_to_html(source);
            assert_eq!(html.matches("<a ").count(), 1, "{html}");
        }
        for source in ["`https://e.org`", "```\nhttps://e.org\n```", "nothttps://e.org", "https://"] {
            let html = render_markdown_to_html(source);
            assert!(!html.contains("<a "), "{html}");
        }
    }

    #[test]
    fn text_around_addresses_is_unchanged() {
        let html = render_markdown_to_html("\"a\" -- https://e.org -- it's");
        assert!(html.contains(&format!("“a” – {} – it’s", link("https://e.org"))), "{html}");
    }

    #[test]
    fn wiki_link_sections_use_heading_ids() {
        let html = render_markdown_to_html("[[Page#What's New]] [[Page]]");
        assert!(html.contains("href=\"Page#whats-new\""), "{html}");
        assert!(html.contains("href=\"Page\""), "{html}");
    }
}
