// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

// Part of UiPlatformWeb (--js-library): the browser side of plUiPlatformWebCanvas and plUiPlatformShell.
//
// DOM events are forwarded to the exported plUiWeb_On* functions (UiPlatformWebCanvas.cpp). Positions are CSS pixels
// relative to the canvas, which are the UI's logical pixels.
addToLibrary({
  $plUiWeb: {
    canvas: null,
    frameRequest: 0,     // requestAnimationFrame id, 0 when none is pending
    frameTimer: 0,       // setTimeout id of a delayed frame request, 0 when none
    frameTimerDue: 0,    // performance.now() when frameTimer fires
    pendingPaste: null,  // the Ctrl+V key waiting for its paste event
    clipboard: '',
    ime: null,           // the hidden text area the browser's IME composes in
    imeWanted: false,    // a text field that takes composed text has the focus
    composing: false,
    held: 0,             // mouse buttons held down, as bits
    mirror: null,        // the screen reader mirror's layer, once it is on
    onLayout: null,      // called when the canvas moves or changes size (the screen reader mirror follows it)
    onKeyDown: null,     // the canvas's key handlers, shared with the screen reader mirror
    onKeyUp: null,
    cursors: ['default', 'text', 'pointer', 'ew-resize', 'ns-resize', 'grabbing'],

    modifiers: (e) => ((e.ctrlKey || e.metaKey) ? 1 : 0) | (e.shiftKey ? 2 : 0) | (e.altKey ? 4 : 0),

    canvasPos: (e) => {
      var rect = plUiWeb.canvas.getBoundingClientRect();
      return [e.clientX - rect.left, e.clientY - rect.top];
    },

    // The canvas, the IME text area and the screen reader mirror count as one: focus moving between them is not a focus
    // change of the UI.
    isOurs: (el) => !!el && (el === plUiWeb.canvas || el === plUiWeb.ime || (!!plUiWeb.mirror && plUiWeb.mirror.contains(el))),

    inMirror: (el) => !!el && !!plUiWeb.mirror && plUiWeb.mirror.contains(el),

    sendComposition: (text, caret) => {
      withStackSave(() => _plUiWeb_OnComposition(stringToUTF8OnStack(text), lengthBytesUTF8(text.substring(0, caret))));
    },

    sendText: (text) => {
      for (var ch of text) {
        var cp = ch.codePointAt(0);
        if (cp >= 32 && cp !== 127) _plUiWeb_OnChar(cp);
      }
    },

    sendKey: (key, code, down, repeat, mods) => {
      withStackSave(() => {
        _plUiWeb_OnKey(stringToUTF8OnStack(key), stringToUTF8OnStack(code), down ? 1 : 0, repeat ? 1 : 0, mods);
      });
    },

    reportSize: () => {
      var c = plUiWeb.canvas;
      if (!c) return;
      _plUiWeb_OnResize(c.clientWidth, c.clientHeight, window.devicePixelRatio || 1);
      if (plUiWeb.onLayout) plUiWeb.onLayout();
    },

    watchPixelRatio: () => {
      // matchMedia fires once when the ratio leaves the given value, so it is renewed on every change.
      var query = window.matchMedia('(resolution: ' + (window.devicePixelRatio || 1) + 'dppx)');
      var onChange = () => {
        query.removeEventListener('change', onChange);
        plUiWeb.reportSize();
        plUiWeb.watchPixelRatio();
      };
      query.addEventListener('change', onChange);
    },
  },

  plUiWeb_Install__deps: ['$plUiWeb', '$UTF8ToString', '$withStackSave', '$stringToUTF8OnStack', '$lengthBytesUTF8',
    'plUiWeb_OnMouseMove', 'plUiWeb_OnMouseButton', 'plUiWeb_OnMouseLeave', 'plUiWeb_OnWheel', 'plUiWeb_OnKey',
    'plUiWeb_OnChar', 'plUiWeb_OnComposition', 'plUiWeb_OnFocus', 'plUiWeb_OnResize', 'plUiWeb_OnPaste', 'plUiWeb_OnSystemTheme'],
  plUiWeb_Install: (selectorPtr) => {
    var canvas = document.querySelector(UTF8ToString(selectorPtr));
    if (!canvas) return 0;
    plUiWeb.canvas = canvas;

    // The canvas takes the keyboard focus so keys reach it, and keeps the browser's own gestures out.
    if (!canvas.hasAttribute('tabindex')) canvas.setAttribute('tabindex', '0');
    canvas.style.outline = 'none';
    canvas.style.touchAction = 'none';
    canvas.addEventListener('contextmenu', (e) => e.preventDefault());

    // An IME composes only in an editable element. While a text field that takes composed text has the focus, this
    // invisible text area, placed at the field's caret, holds the keyboard focus (see plUiWeb_SetTextInput), so the
    // IME's candidate window opens next to the caret. Keys reach the same handlers from either element.
    var ime = document.createElement('textarea');
    ime.setAttribute('aria-hidden', 'true');
    ime.setAttribute('autocomplete', 'off');
    ime.setAttribute('autocorrect', 'off');
    ime.setAttribute('autocapitalize', 'off');
    ime.setAttribute('spellcheck', 'false');
    ime.tabIndex = -1;
    ime.style.cssText = 'position:fixed;left:0;top:0;width:2px;height:16px;padding:0;margin:0;border:0;outline:none;' +
      'resize:none;overflow:hidden;opacity:0;color:transparent;background:transparent;caret-color:transparent;' +
      'pointer-events:none;white-space:pre;font-size:16px;line-height:1';
    document.body.appendChild(ime);
    plUiWeb.ime = ime;

    var toButton = (b) => (b === 0 ? 0 : b === 2 ? 1 : b === 1 ? 2 : -1); // DOM left/middle/right to plUiMouseButton

    canvas.addEventListener('mousedown', (e) => {
      var button = toButton(e.button);
      if (button < 0) return;
      // While the screen reader mirror holds the focus for the focused widget, it keeps it.
      if (!plUiWeb.inMirror(document.activeElement)) (plUiWeb.imeWanted ? ime : canvas).focus({ preventScroll: true });
      plUiWeb.held |= 1 << button;
      var p = plUiWeb.canvasPos(e);
      _plUiWeb_OnMouseButton(button, 1, e.detail || 1, p[0], p[1], plUiWeb.modifiers(e));
      e.preventDefault();
    });

    // Moves and releases are watched on the window, so a drag keeps working outside the canvas.
    window.addEventListener('mouseup', (e) => {
      var button = toButton(e.button);
      if (button < 0 || !(plUiWeb.held & (1 << button))) return;
      plUiWeb.held &= ~(1 << button);
      var p = plUiWeb.canvasPos(e);
      _plUiWeb_OnMouseButton(button, 0, 0, p[0], p[1], plUiWeb.modifiers(e));
    });

    window.addEventListener('mousemove', (e) => {
      if (e.target !== canvas && !plUiWeb.held) return;
      var p = plUiWeb.canvasPos(e);
      _plUiWeb_OnMouseMove(p[0], p[1]);
    });

    canvas.addEventListener('mouseleave', () => {
      if (!plUiWeb.held) _plUiWeb_OnMouseLeave();
    });

    canvas.addEventListener('wheel', (e) => {
      _plUiWeb_OnWheel(e.deltaX, e.deltaY, e.deltaMode);
      e.preventDefault();
    }, { passive: false });

    var onKeyDown = (e) => {
      // Keys the IME takes while it composes stay with it. 229 is the code of every key an IME processes.
      if (e.isComposing || e.keyCode === 229) return;

      var ctrl = e.ctrlKey || e.metaKey;
      var key = e.key || '';
      var lower = key.toLowerCase();
      var mods = plUiWeb.modifiers(e);

      // Reload and the developer tools stay with the browser.
      if (key === 'F5' || key === 'F12' || (ctrl && e.shiftKey && (lower === 'i' || lower === 'j'))) return;

      if (ctrl && !e.altKey && lower === 'v') {
        // The browser hands the clipboard text only to the paste event this key causes, so the key waits for it.
        // Without a paste event (nothing textual to paste) the key is delivered on its own.
        if (e.repeat) { e.preventDefault(); return; }
        var pending = { key: key, code: e.code || '', mods: mods };
        plUiWeb.pendingPaste = pending;
        setTimeout(() => {
          if (plUiWeb.pendingPaste === pending) {
            plUiWeb.pendingPaste = null;
            plUiWeb.sendKey(pending.key, pending.code, true, false, pending.mods);
          }
        }, 250);
        return;
      }

      plUiWeb.sendKey(key, e.code || '', true, e.repeat, mods);

      // Typed text: one code point that is not a shortcut. AltGr arrives as Ctrl+Alt on Windows.
      var altGr = e.getModifierState && e.getModifierState('AltGraph');
      if (!e.isComposing && Array.from(key).length === 1 && (!ctrl || altGr)) {
        var cp = key.codePointAt(0);
        if (cp >= 32 && cp !== 127) _plUiWeb_OnChar(cp);
      }

      // Copy and cut keep their default, so the copy event and the transient user activation that
      // navigator.clipboard.writeText needs both happen. Everything else is the UI's.
      if (!(ctrl && !e.altKey && (lower === 'c' || lower === 'x'))) e.preventDefault();
    };

    var onKeyUp = (e) => {
      if (e.isComposing || e.keyCode === 229) return;
      plUiWeb.sendKey(e.key || '', e.code || '', false, false, plUiWeb.modifiers(e));
      e.preventDefault();
    };

    plUiWeb.onKeyDown = onKeyDown;
    plUiWeb.onKeyUp = onKeyUp;
    canvas.addEventListener('keydown', onKeyDown);
    canvas.addEventListener('keyup', onKeyUp);
    ime.addEventListener('keydown', onKeyDown);
    ime.addEventListener('keyup', onKeyUp);

    // The composition is the text area's value between compositionstart and compositionend; the committed text then
    // arrives as typed characters and the text area is emptied for the next one.
    ime.addEventListener('compositionstart', () => {
      plUiWeb.composing = true;
      ime.value = '';
    });
    ime.addEventListener('compositionend', (e) => {
      plUiWeb.composing = false;
      ime.value = '';
      plUiWeb.sendComposition('', 0);
      plUiWeb.sendText(e.data || '');
    });
    ime.addEventListener('input', (e) => {
      if (plUiWeb.composing) {
        var end = ime.selectionEnd;
        plUiWeb.sendComposition(ime.value, end === null || end === undefined ? ime.value.length : end);
        return;
      }
      // Text that came without a key carrying it, as on-screen keyboards send it.
      if (e.inputType === 'insertText' && e.data) plUiWeb.sendText(e.data);
      ime.value = '';
    });

    document.addEventListener('paste', (e) => {
      var text = e.clipboardData ? e.clipboardData.getData('text/plain') : '';
      plUiWeb.clipboard = text;
      withStackSave(() => _plUiWeb_OnPaste(stringToUTF8OnStack(text)));
      var pending = plUiWeb.pendingPaste;
      plUiWeb.pendingPaste = null;
      if (pending) plUiWeb.sendKey(pending.key, pending.code, true, false, pending.mods);
      e.preventDefault();
    });

    var onFocus = (e) => {
      // Coming back to the page while a text field wants the IME hands the focus on to the text area.
      if (e.target === canvas && plUiWeb.imeWanted) ime.focus({ preventScroll: true });
      if (!plUiWeb.isOurs(e.relatedTarget)) _plUiWeb_OnFocus(1);
    };
    var onBlur = (e) => {
      if (plUiWeb.isOurs(e.relatedTarget)) return;
      plUiWeb.held = 0;
      _plUiWeb_OnFocus(0);
    };
    canvas.addEventListener('focus', onFocus);
    canvas.addEventListener('blur', onBlur);
    ime.addEventListener('focus', onFocus);
    ime.addEventListener('blur', onBlur);

    window.addEventListener('resize', plUiWeb.reportSize);
    if (typeof ResizeObserver !== 'undefined') new ResizeObserver(plUiWeb.reportSize).observe(canvas);
    plUiWeb.watchPixelRatio();
    document.addEventListener('visibilitychange', plUiWeb.reportSize);
    window.matchMedia('(prefers-color-scheme: light)').addEventListener('change', () => _plUiWeb_OnSystemTheme());
    // plUiPlatformShell::GetDisplaySettings() reads these.
    for (var q of ['(forced-colors: active)', '(prefers-contrast: more)', '(prefers-reduced-motion: reduce)'])
      window.matchMedia(q).addEventListener('change', () => _plUiWeb_OnSystemTheme());

    plUiWeb.reportSize();
    canvas.focus({ preventScroll: true });
    return 1;
  },

  plUiWeb_Uninstall__deps: ['$plUiWeb'],
  plUiWeb_Uninstall: () => {
    // Listeners stay attached; they only reach C++ while a canvas host exists.
    if (plUiWeb.frameRequest) cancelAnimationFrame(plUiWeb.frameRequest);
    if (plUiWeb.frameTimer) clearTimeout(plUiWeb.frameTimer);
    plUiWeb.frameRequest = 0;
    plUiWeb.frameTimer = 0;
  },

  plUiWeb_RequestFrame__deps: ['$plUiWeb', 'plUiWeb_OnFrame', '$callUserCallback'],
  plUiWeb_RequestFrame: (delayMs) => {
    var runFrame = () => {
      plUiWeb.frameRequest = 0;
      callUserCallback(() => _plUiWeb_OnFrame());
    };

    if (plUiWeb.frameRequest) return; // a frame is already coming

    if (delayMs <= 0) {
      if (plUiWeb.frameTimer) {
        clearTimeout(plUiWeb.frameTimer);
        plUiWeb.frameTimer = 0;
      }
      plUiWeb.frameRequest = requestAnimationFrame(runFrame);
      return;
    }

    // A later request never postpones an earlier one.
    var due = performance.now() + delayMs;
    if (plUiWeb.frameTimer && plUiWeb.frameTimerDue <= due) return;
    if (plUiWeb.frameTimer) clearTimeout(plUiWeb.frameTimer);
    plUiWeb.frameTimerDue = due;
    plUiWeb.frameTimer = setTimeout(() => {
      plUiWeb.frameTimer = 0;
      if (!plUiWeb.frameRequest) plUiWeb.frameRequest = requestAnimationFrame(runFrame);
    }, delayMs);
  },

  plUiWeb_SetCursor__deps: ['$plUiWeb'],
  plUiWeb_SetCursor: (cursor) => {
    if (plUiWeb.canvas) plUiWeb.canvas.style.cursor = plUiWeb.cursors[cursor] || 'default';
  },

  // Called after a frame with plUiContext::GetTextInputRequest(). The rectangle is the caret in CSS pixels of the canvas.
  plUiWeb_SetTextInput__deps: ['$plUiWeb'],
  plUiWeb_SetTextInput: (active, allowIme, x, y, w, h) => {
    var ime = plUiWeb.ime;
    var canvas = plUiWeb.canvas;
    if (!ime || !canvas) return;

    plUiWeb.imeWanted = !!(active && allowIme);
    var rect = canvas.getBoundingClientRect();
    var height = Math.max(h, 1);
    ime.style.left = (rect.left + x) + 'px';
    ime.style.top = (rect.top + y) + 'px';
    ime.style.height = height + 'px';
    ime.style.fontSize = height + 'px';

    // While the screen reader mirror is on, the focused field's own input element takes the IME.
    if (plUiWeb.imeWanted && document.activeElement === canvas && !plUiWeb.mirror) ime.focus({ preventScroll: true });
    else if (!plUiWeb.imeWanted && document.activeElement === ime) canvas.focus({ preventScroll: true });
  },

  plUiWeb_SetTitle__deps: ['$UTF8ToString'],
  plUiWeb_SetTitle: (titlePtr) => {
    document.title = UTF8ToString(titlePtr);
  },

  plUiWeb_IsHidden: () => (document.hidden ? 1 : 0),

  plUiWeb_IsSystemLight: () => (window.matchMedia('(prefers-color-scheme: light)').matches ? 1 : 0),

  // Bits: 1 high contrast (forced colours or "more contrast"), 2 reduced motion, 4 forced colours (system colours apply).
  plUiWeb_GetDisplaySettings: () => {
    var mq = (q) => window.matchMedia(q).matches;
    var forced = mq('(forced-colors: active)');
    return (forced || mq('(prefers-contrast: more)') ? 1 : 0) | (mq('(prefers-reduced-motion: reduce)') ? 2 : 0) | (forced ? 4 : 0);
  },

  // A CSS system colour (Canvas, CanvasText, Highlight, ...) as 0xRRGGBB, or -1 when the browser cannot say.
  plUiWeb_GetSystemColor__deps: ['$UTF8ToString'],
  plUiWeb_GetSystemColor: (namePtr) => {
    var probe = document.createElement('div');
    probe.style.display = 'none';
    probe.style.color = UTF8ToString(namePtr);
    document.body.appendChild(probe);
    var rgb = getComputedStyle(probe).color.match(/\d+(\.\d+)?/g);
    probe.remove();
    if (!rgb || rgb.length < 3) return -1;
    return ((Math.round(+rgb[0]) & 255) << 16) | ((Math.round(+rgb[1]) & 255) << 8) | (Math.round(+rgb[2]) & 255);
  },

  plUiWeb_WriteClipboard__deps: ['$plUiWeb', '$UTF8ToString'],
  plUiWeb_WriteClipboard: (textPtr) => {
    var text = UTF8ToString(textPtr);
    plUiWeb.clipboard = text;
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).catch((e) => console.warn('Clipboard write refused: ' + e));
      return 1;
    }
    return 0;
  },

  plUiWeb_ReadClipboard__deps: ['$plUiWeb', '$stringToNewUTF8'],
  plUiWeb_ReadClipboard: () => stringToNewUTF8(plUiWeb.clipboard || ''),

  plUiWeb_OpenUrl__deps: ['$UTF8ToString'],
  plUiWeb_OpenUrl: (urlPtr) => (window.open(UTF8ToString(urlPtr), '_blank', 'noopener') ? 1 : 0),

  // window.alert and window.confirm are the browser's own modal dialogs, and they block like native message boxes.
  plUiWeb_Alert__deps: ['$UTF8ToString'],
  plUiWeb_Alert: (textPtr) => window.alert(UTF8ToString(textPtr)),

  plUiWeb_Confirm__deps: ['$UTF8ToString'],
  plUiWeb_Confirm: (textPtr) => (window.confirm(UTF8ToString(textPtr)) ? 1 : 0),

  // --- The screen reader mirror ---
  //
  // One transparent element per accessibility node, laid over the canvas at the node's bounds and nested as the tree
  // is, with ARIA roles and states. Text fields are real input elements. plUiWeb_AccessSync() receives each changed
  // frame as JSON (plUiAccessFrame::WriteJson) and patches the elements in place; clicks, focus moves and edits a
  // screen reader makes on them go back to C++ as accessibility requests.

  $plUiWebAccess__deps: ['$plUiWeb', '$withStackSave', '$stringToUTF8OnStack', 'plUiWeb_OnAccessAction', 'plUiWeb_OnAccessActivate', 'plUiWeb_OnFocus',
    'plUiWeb_OnComposition', 'plUiWeb_OnChar'],
  $plUiWebAccess: {
    layer: null,       // the element over the canvas that holds everything below
    placeholder: null, // the button that turns the mirror on, until it is on
    polite: null,      // live regions for announcements
    assertive: null,
    elements: null,    // Map: node id -> element
    focusId: 0,
    active: false,
    selfFocus: false,  // set while the mirror moves the DOM focus itself

    // Node array fields, as plUiAccessFrame::kJsonFields lists them.
    F: { id: 0, parent: 1, role: 2, name: 3, desc: 4, value: 5, states: 6, actions: 7, x: 8, y: 9, w: 10, h: 11, level: 12, pos: 13, size: 14,
      row: 15, col: 16, rowCount: 17, colCount: 18, caret: 19, selStart: 20, selEnd: 21, live: 22, now: 23, min: 24, max: 25, roleDesc: 26,
      shortcut: 27, owner: 28 },

    // plUiAccessState and plUiAccessAction bits.
    S: { focusable: 1, focused: 2, selected: 4, checked: 8, mixed: 16, pressed: 32, expandable: 64, expanded: 128, disabled: 256, readOnly: 512,
      modal: 2048, multiline: 4096, multiselectable: 8192, hasPopup: 16384, busy: 32768, invalid: 65536, checkable: 262144 },
    A: { press: 1, toggle: 2, focus: 4, setValue: 32, expand: 64, collapse: 128, select: 256 },

    roles: { Group: 'group', Button: 'button', SplitButton: 'button', Switch: 'switch', CheckBox: 'checkbox', RadioButton: 'radio',
      RadioGroup: 'radiogroup', Slider: 'slider', SpinButton: 'spinbutton', ComboBox: 'combobox', ListBox: 'listbox', ListItem: 'option',
      Table: 'grid', Row: 'row', Cell: 'gridcell', ColumnHeader: 'columnheader', Tree: 'tree', TreeItem: 'treeitem', MenuBar: 'menubar',
      Menu: 'menu', MenuItem: 'menuitem', Separator: 'separator', Dialog: 'dialog', AlertDialog: 'alertdialog', Tooltip: 'tooltip',
      Status: 'note', Alert: 'note', TabList: 'tablist', Tab: 'tab', TabPanel: 'tabpanel', Log: 'log', ProgressBar: 'progressbar',
      Link: 'link', ScrollArea: 'group', Canvas: 'group', Image: 'img', Toolbar: 'toolbar', StatusBar: 'group' },

    // Toasts and the log are announced through the live regions below, so their elements are not live regions too.
    roleDescriptions: { Status: 'status', Alert: 'alert', Canvas: 'canvas', StatusBar: 'status bar' },

    selectableRoles: { tab: 1, option: 1, row: 1, treeitem: 1, gridcell: 1 },

    post: (id, action, value) => {
      withStackSave(() => _plUiWeb_OnAccessAction(id, action, stringToUTF8OnStack(value || ''), 0, 0, 0, 0));
    },

    // Keeps the layer over the canvas: same offset parent, same content box.
    place: () => {
      var a = plUiWebAccess, c = plUiWeb.canvas, l = a.layer;
      if (!c || !l) return;
      l.style.left = (c.offsetLeft + c.clientLeft) + 'px';
      l.style.top = (c.offsetTop + c.clientTop) + 'px';
      l.style.width = c.clientWidth + 'px';
      l.style.height = c.clientHeight + 'px';
    },

    attr: (el, name, value) => {
      if (value === null || value === undefined || value === false) {
        if (el.hasAttribute(name)) el.removeAttribute(name);
        return;
      }
      var s = String(value);
      if (el.getAttribute(name) !== s) el.setAttribute(name, s);
    },

    isTextField: (n) => {
      var F = plUiWebAccess.F;
      return n[F.caret] >= 0 && (n[F.role] === 'TextField' || n[F.role] === 'SpinButton');
    },

    tagFor: (n) => {
      var a = plUiWebAccess;
      if (!a.isTextField(n)) return 'DIV';
      return (n[a.F.states] & a.S.multiline) ? 'TEXTAREA' : 'INPUT';
    },

    create: (tag) => {
      var el = document.createElement(tag);
      el.style.position = 'absolute';
      el.style.margin = '0';
      el.style.padding = '0';
      el.style.border = '0';
      el.style.boxSizing = 'border-box';
      el.style.overflow = 'hidden';
      if (tag === 'INPUT') el.type = 'text';
      return el;
    },

    // Updates the element of node n under parent (null for a node directly in the layer). hasChildren: whether other
    // nodes nest in it; gridHeader: whether the grid it is part of has a header row.
    update: (el, n, parent, hasChildren, gridHeader) => {
      var a = plUiWebAccess, F = a.F, S = a.S, set = (k, v) => a.attr(el, k, v);
      var states = n[F.states], role = a.roles[n[F.role]] || null, isText = a.isTextField(n);
      el._plNode = n;

      if (role === 'menuitem' && (states & S.checkable)) role = 'menuitemcheckbox';
      if (isText && n[F.role] === 'TextField') role = null; // an input is a textbox already

      set('id', 'plui-' + n[F.id]);
      set('role', role);
      el.style.left = (n[F.x] - (parent ? parent[F.x] : 0)) + 'px';
      el.style.top = (n[F.y] - (parent ? parent[F.y] : 0)) + 'px';
      el.style.width = Math.max(n[F.w], 1) + 'px';
      el.style.height = Math.max(n[F.h], 1) + 'px';

      // Static text reads its name as content; everything else is labelled.
      var name = n[F.name], value = n[F.value], plainText = !role && !isText && n[F.role] !== 'Window';
      if (plainText && !hasChildren) {
        set('aria-label', null);
        if (el.textContent !== name) el.textContent = name;
      } else {
        set('aria-label', name || null);
      }

      var desc = n[F.desc];
      var hasRange = n[F.now] !== null;
      if (role === 'columnheader') {
        set('aria-sort', value === 'ascending' ? 'ascending' : value === 'descending' ? 'descending' : null);
      } else if (role === 'combobox' && !hasChildren && !isText) {
        if (el.textContent !== value) el.textContent = value;
      } else if (value && !hasRange && !isText && !plainText) {
        desc = desc ? desc + ', ' + value : value;
      }
      set('aria-description', desc || null);

      set('aria-valuenow', hasRange ? n[F.now] : null);
      set('aria-valuemin', hasRange ? n[F.min] : null);
      set('aria-valuemax', hasRange ? n[F.max] : null);
      set('aria-valuetext', hasRange && value && value !== String(n[F.now]) ? value : null);

      var checkable = (states & S.checkable) || role === 'switch' || role === 'checkbox' || role === 'radio';
      set('aria-checked', checkable ? ((states & S.mixed) ? 'mixed' : (states & S.checked) ? 'true' : 'false') : null);
      set('aria-pressed', role === 'button' && (states & S.pressed) ? 'true' : null);
      set('aria-selected', a.selectableRoles[role] ? ((states & S.selected) ? 'true' : 'false') : null);
      set('aria-expanded', (states & S.expandable) ? ((states & S.expanded) ? 'true' : 'false') : null);
      set('aria-disabled', (states & S.disabled) ? 'true' : null);
      set('aria-readonly', (states & S.readOnly) && !isText ? 'true' : null);
      set('aria-modal', (states & S.modal) ? 'true' : null);
      set('aria-multiselectable', (states & S.multiselectable) ? 'true' : null);
      set('aria-haspopup', (states & S.hasPopup) ? (role === 'combobox' ? 'listbox' : 'menu') : null);
      set('aria-busy', (states & S.busy) ? 'true' : null);
      set('aria-invalid', (states & S.invalid) ? 'true' : null);
      set('aria-level', n[F.level] > 0 ? n[F.level] : null);
      set('aria-posinset', n[F.pos] > 0 ? n[F.pos] : null);
      set('aria-setsize', n[F.size] > 0 ? n[F.size] : null);
      set('aria-live', role === 'log' ? 'off' : null);

      // Grids count the header row as row 1.
      set('aria-rowcount', role === 'grid' && n[F.rowCount] >= 0 ? n[F.rowCount] + (gridHeader ? 1 : 0) : null);
      set('aria-colcount', role === 'grid' && n[F.colCount] >= 0 ? n[F.colCount] : null);
      set('aria-rowindex', role === 'row' ? (n[F.row] >= 0 ? n[F.row] + (gridHeader ? 2 : 1) : (gridHeader ? 1 : null)) : null);
      set('aria-colindex', (role === 'gridcell' || role === 'columnheader') && n[F.col] >= 0 ? n[F.col] + 1 : null);

      var roleDesc = n[F.role] === 'TextField' ? '' : n[F.roleDesc];
      set('aria-roledescription', roleDesc || a.roleDescriptions[n[F.role]] || null);
      set('aria-keyshortcuts', n[F.shortcut] ? n[F.shortcut].replace(/Ctrl/g, 'Control') : null);
      set('tabindex', (states & (S.focusable | S.focused)) || isText ? '-1' : null);

      if (isText) {
        if (el.tagName === 'INPUT') el.type = n[F.roleDesc] === 'password' ? 'password' : 'text';
        if (el.value !== value) el.value = value;
        el.readOnly = !!(states & S.readOnly);
        // Only the focused field's selection is set: moving it in another field can take the focus in some browsers.
        var s = n[F.selStart], e = n[F.selEnd];
        if (document.activeElement === el && s >= 0 && (el.selectionStart !== s || el.selectionEnd !== e))
          el.setSelectionRange(s, e, n[F.caret] === s && s !== e ? 'backward' : 'forward');
      }
    },

    sync: (json) => {
      var a = plUiWebAccess, F = a.F, data = JSON.parse(json), nodes = data.nodes;
      a.place();

      var byId = new Map(), hasChildren = new Set(), seen = new Set(), headers = new Set(), controls = new Map();
      for (var i = 0; i < nodes.length; ++i) {
        byId.set(nodes[i][F.id], nodes[i]);
        hasChildren.add(nodes[i][F.parent]);
      }

      // The grids with a header row, and the popups each widget controls.
      var gridOf = (n) => {
        for (var p = byId.get(n[F.parent]); p; p = byId.get(p[F.parent])) if (p[F.role] === 'Table') return p[F.id];
        return 0;
      };
      for (var i = 0; i < nodes.length; ++i) {
        var n = nodes[i];
        if (n[F.role] === 'ColumnHeader') headers.add(gridOf(n));
        if (n[F.owner]) {
          if (!controls.has(n[F.owner])) controls.set(n[F.owner], []);
          controls.get(n[F.owner]).push('plui-' + n[F.id]);
        }
      }

      // Nodes come parents first and siblings in order; each element goes right after the sibling placed before it.
      // Elements only move when the order changed, since moving one drops the DOM focus inside it.
      var placed = new Map();
      placed.set(a.layer, a.assertive);
      for (var i = 0; i < nodes.length; ++i) {
        var n = nodes[i], id = n[F.id], parent = byId.get(n[F.parent]);
        var parentEl = (parent && a.elements.get(n[F.parent])) || a.layer;
        var tag = a.tagFor(n), el = a.elements.get(id);
        if (el && el.tagName !== tag) {
          el.remove();
          el = null;
        }
        if (!el) {
          el = a.create(tag);
          a.elements.set(id, el);
        }
        seen.add(id);

        var prev = placed.get(parentEl);
        var want = prev ? prev.nextElementSibling : parentEl.firstElementChild;
        if (want !== el) parentEl.insertBefore(el, want || null);
        placed.set(parentEl, el);

        var grid = n[F.role] === 'Table' ? id : (n[F.role] === 'Row' || n[F.role] === 'Cell' || n[F.role] === 'ColumnHeader' ? gridOf(n) : 0);
        a.update(el, n, parentEl !== a.layer ? parent : null, hasChildren.has(id), grid !== 0 && headers.has(grid));
        a.attr(el, 'aria-controls', controls.has(id) ? controls.get(id).join(' ') : null);
      }

      for (var [id, el] of a.elements) {
        if (!seen.has(id)) {
          el.remove();
          a.elements.delete(id);
        }
      }

      // The focused widget holds the DOM focus while the page's focus is in the UI.
      a.focusId = data.focus;
      var target = a.elements.get(data.focus) || plUiWeb.canvas;
      if (plUiWeb.isOurs(document.activeElement) && document.activeElement !== target) {
        a.selfFocus = true;
        target.focus({ preventScroll: true });
        a.selfFocus = false;
      }

      var polite = [], assertive = [];
      for (var k = 0; k < data.announce.length; ++k) (data.announce[k][0] ? assertive : polite).push(data.announce[k][1]);
      a.announce(a.polite, polite);
      a.announce(a.assertive, assertive);
    },

    announce: (region, texts) => {
      if (!texts.length) return;
      // Emptied first, so the same words twice are still a change.
      region.textContent = '';
      setTimeout(() => { region.textContent = texts.join('. '); }, 50);
    },

    // What a click from a screen reader means for a node.
    clickAction: (n) => {
      var a = plUiWebAccess, F = a.F, A = a.A, act = n[F.actions];
      if (act & A.toggle) return A.toggle;
      if (act & A.press) return A.press;
      if (act & A.select) return A.select;
      if (act & (A.expand | A.collapse)) return (n[F.states] & a.S.expanded) ? A.collapse : A.expand;
      return A.focus;
    },

    nodeOf: (target) => {
      for (var el = target; el && el !== plUiWebAccess.layer; el = el.parentElement) if (el._plNode) return el;
      return null;
    },

    activate: () => {
      var a = plUiWebAccess;
      if (a.active) return;
      a.active = true;
      plUiWeb.mirror = a.layer;
      var hadFocus = a.placeholder && document.activeElement === a.placeholder;
      if (a.placeholder) a.placeholder.remove();
      a.placeholder = null;
      if (hadFocus) plUiWeb.canvas.focus({ preventScroll: true });
      _plUiWeb_OnAccessActivate();
    },

    install: () => {
      var a = plUiWebAccess, canvas = plUiWeb.canvas;
      if (a.layer || !canvas || !canvas.parentNode) return;
      a.elements = new Map();

      var layer = document.createElement('div');
      layer.style.position = 'absolute';
      layer.style.overflow = 'hidden';
      layer.style.pointerEvents = 'none';
      layer.style.opacity = '0';
      layer.style.margin = '0';
      layer.style.padding = '0';
      canvas.parentNode.insertBefore(layer, canvas); // before the canvas: screen readers meet the mirror first
      a.layer = layer; // plUiWeb.mirror is set once the mirror is on, so the IME text area works until then

      var region = (live) => {
        var r = document.createElement('div');
        r.setAttribute('aria-live', live);
        r.setAttribute('aria-atomic', 'true');
        r.style.position = 'absolute';
        r.style.width = '1px';
        r.style.height = '1px';
        layer.appendChild(r);
        return r;
      };
      a.polite = region('polite');
      a.assertive = region('assertive');

      var button = document.createElement('button');
      button.textContent = 'Turn on screen reader support';
      button.style.position = 'absolute';
      button.style.width = '1px';
      button.style.height = '1px';
      button.addEventListener('click', a.activate);
      layer.insertBefore(button, a.polite);
      a.placeholder = button;

      layer.addEventListener('click', (e) => {
        var el = a.nodeOf(e.target);
        if (!a.active || !el) return;
        e.preventDefault();
        a.post(el._plNode[a.F.id], a.clickAction(el._plNode));
      });

      layer.addEventListener('focusin', (e) => {
        if (!plUiWeb.isOurs(e.relatedTarget)) _plUiWeb_OnFocus(1);
        var el = a.nodeOf(e.target);
        // A screen reader moving the focus is a Focus request; the mirror following the UI's focus is not.
        if (a.active && !a.selfFocus && el && el._plNode[a.F.id] !== a.focusId) a.post(el._plNode[a.F.id], a.A.focus);
      });
      layer.addEventListener('focusout', (e) => {
        if (plUiWeb.isOurs(e.relatedTarget)) return;
        plUiWeb.held = 0;
        _plUiWeb_OnFocus(0);
      });

      // Keys typed into the mirror are the UI's, as on the canvas; the placeholder button keeps its own.
      layer.addEventListener('keydown', (e) => { if (a.active && plUiWeb.onKeyDown) plUiWeb.onKeyDown(e); });
      layer.addEventListener('keyup', (e) => { if (a.active && plUiWeb.onKeyUp) plUiWeb.onKeyUp(e); });

      // A screen reader or dictation can set a field's text without keys. Typing never gets here (the key handler takes
      // it), nor does an IME's composition, which goes through the composition events below.
      layer.addEventListener('input', (e) => {
        var el = a.nodeOf(e.target);
        if (!a.active || !el || plUiWeb.composing || e.isComposing || e.inputType === 'insertCompositionText') return;
        if (el.tagName === 'INPUT' || el.tagName === 'TEXTAREA') a.post(el._plNode[a.F.id], a.A.setValue, el.value);
      });

      // An IME composes in the focused field's input: the composition is the event's data, and the committed text is
      // typed into the UI as the IME text area does it. The input shows the UI's text again on the next frame.
      layer.addEventListener('compositionstart', () => { plUiWeb.composing = true; });
      layer.addEventListener('compositionupdate', (e) => {
        var text = e.data || '';
        plUiWeb.sendComposition(text, text.length);
      });
      layer.addEventListener('compositionend', (e) => {
        plUiWeb.composing = false;
        plUiWeb.sendComposition('', 0);
        plUiWeb.sendText(e.data || '');
        var el = a.nodeOf(e.target);
        if (el && el._plNode) el.value = el._plNode[a.F.value];
      });

      plUiWeb.onLayout = a.place;
      a.place();
      if (Module['plUiAccessibility'] === true) a.activate();
    },

    uninstall: () => {
      var a = plUiWebAccess;
      if (a.layer) a.layer.remove();
      a.layer = a.placeholder = a.polite = a.assertive = null;
      a.elements = null;
      a.active = false;
      a.focusId = 0;
      plUiWeb.mirror = null;
      plUiWeb.onLayout = null;
    },
  },

  plUiWeb_AccessInstall__deps: ['$plUiWebAccess'],
  plUiWeb_AccessInstall: () => plUiWebAccess.install(),

  plUiWeb_AccessUninstall__deps: ['$plUiWebAccess'],
  plUiWeb_AccessUninstall: () => plUiWebAccess.uninstall(),

  plUiWeb_AccessSync__deps: ['$plUiWebAccess', '$UTF8ToString'],
  plUiWeb_AccessSync: (jsonPtr) => {
    if (plUiWebAccess.layer && plUiWebAccess.active) plUiWebAccess.sync(UTF8ToString(jsonPtr));
  },

  plUiWeb_ReportFatalError__deps: ['$UTF8ToString'],
  plUiWeb_ReportFatalError: (messagePtr) => {
    var message = UTF8ToString(messagePtr);
    console.error(message);
    if (typeof Module['plUiOnFatalError'] === 'function') Module['plUiOnFatalError'](message);
  },
});
