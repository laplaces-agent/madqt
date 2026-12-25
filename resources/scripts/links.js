// Link behavior inside a document. LinkPolicyWebPage injects this into an
// isolated script world, so documents can neither see nor change it.
(function () {
    'use strict';

    var noticeTimer = 0;

    function notify(message) {
        var id = 'madqt-notice-5c0d1e';
        var notice = document.getElementById(id);
        if (!notice) {
            notice = document.createElement('div');
            notice.id = id;
            notice.setAttribute('role', 'status');
            notice.style.cssText = 'position:fixed;left:50%;bottom:32px;transform:translateX(-50%);'
                + 'max-width:80%;padding:8px 14px;border-radius:6px;background:#2b2b2b;color:#fff;'
                + 'font:14px sans-serif;overflow-wrap:anywhere;z-index:2147483647;'
                + 'box-shadow:0 2px 10px rgba(0,0,0,.35)';
            document.body.appendChild(notice);
        }
        notice.textContent = message;
        clearTimeout(noticeTimer);
        noticeTimer = setTimeout(function () { notice.remove(); }, 4000);
    }

    // Ignores case and runs of hyphens, which differ between slug schemes.
    function looseKey(id) {
        return id.toLowerCase().replace(/-+/g, '-');
    }

    function exactSection(id) {
        return document.getElementById(id) || document.getElementsByName(id)[0] || null;
    }

    function looseSection(id) {
        var key = looseKey(id);
        return Array.from(document.querySelectorAll('[id], a[name]')).find(function (element) {
            return looseKey(element.id || element.getAttribute('name')) === key;
        });
    }

    // Scrolls to a section, or to the top when `id` is empty.
    function goTo(id) {
        var section = id ? exactSection(id) || looseSection(id) : null;
        if (!section) {
            if (id === '' || id.toLowerCase() === 'top') {
                window.scrollTo(0, 0);
            } else {
                notify('No section named “' + id + '”');
            }
            return;
        }
        section.scrollIntoView();
        // Late font layout moves the section, so scroll again once it settles.
        if (document.fonts && document.fonts.status === 'loading') {
            document.fonts.ready.then(function () { section.scrollIntoView(); });
        }
    }

    function decode(fragment) {
        try {
            return decodeURIComponent(fragment);
        } catch (error) {
            return fragment;
        }
    }

    function onClick(event) {
        var link = event.target instanceof Element ? event.target.closest('a') : null;
        // Right-clicks also arrive as auxclick; leave them to the context menu.
        if (!link || event.defaultPrevented || event.button > 1) {
            return;
        }
        // SVG links, as in mermaid diagrams, may use the older attribute.
        var href = link.getAttribute('href');
        if (href === null) {
            href = link.getAttribute('xlink:href');
        }
        if (href === null) {
            return;
        }
        href = href.trim();

        // Resolved by a plain, detached HTML link: it also carries clicks that
        // would otherwise ask for a new tab or window, which the viewer lacks.
        var plain = document.createElement('a');
        plain.href = href;

        if (href === '' || plain.protocol === 'javascript:') {
            event.preventDefault();
        } else if (href[0] === '#') {
            event.preventDefault();
            goTo(decode(href.slice(1)));
        } else if (event.button === 1 || event.ctrlKey || event.shiftKey || event.altKey || event.metaKey
                   || link.hasAttribute('target')) {
            event.preventDefault();
            plain.click();
        }
    }

    document.addEventListener('click', onClick);
    document.addEventListener('auxclick', onClick);

    window.madqtLinks = {goTo: goTo, notify: notify};
})();
