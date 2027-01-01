import 'dart:async';

import 'package:material_ui/material_ui.dart';
import 'package:flutter/services.dart';

import '../controllers/browser_controller.dart';

class BrowserShortcuts extends StatelessWidget {
  const BrowserShortcuts({
    super.key,
    required this.controller,
    required this.searchFocus,
    required this.open,
    required this.create,
    required this.extract,
    required this.delete,
    required this.rename,
    required this.child,
  });
  final BrowserController controller;
  final FocusNode searchFocus;
  final Future<void> Function() open;
  final Future<void> Function() create;
  final Future<void> Function(bool) extract;
  final Future<void> Function() delete;
  final Future<void> Function() rename;
  final Widget child;
  @override
  Widget build(BuildContext context) {
    final c = controller;
    return Focus(
      onKeyEvent: (_, event) {
        if (event is! KeyDownEvent ||
            ModalRoute.of(context)?.isCurrent != true) {
          return KeyEventResult.ignored;
        }
        final focus = FocusManager.instance.primaryFocus?.context;
        if (focus?.widget is EditableText ||
            focus?.findAncestorWidgetOfExactType<EditableText>() != null) {
          return KeyEventResult.ignored;
        }
        final keyboard = HardwareKeyboard.instance;
        final mac = Theme.of(context).platform == TargetPlatform.macOS;
        final primary = mac
            ? keyboard.isMetaPressed
            : keyboard.isControlPressed;
        final key = event.logicalKey;
        if ((keyboard.isAltPressed && key == LogicalKeyboardKey.arrowLeft) ||
            key == LogicalKeyboardKey.browserBack) {
          unawaited(c.back());
        } else if ((keyboard.isAltPressed &&
                key == LogicalKeyboardKey.arrowRight) ||
            key == LogicalKeyboardKey.browserForward) {
          unawaited(c.forward());
        } else if (primary && key == LogicalKeyboardKey.keyO) {
          unawaited(open());
        } else if (primary &&
            key == LogicalKeyboardKey.keyN &&
            !c.operations.busy) {
          unawaited(create());
        } else if (primary &&
            key == LogicalKeyboardKey.keyE &&
            c.archive != 0 &&
            !c.busy &&
            !c.operations.busy) {
          unawaited(extract(keyboard.isShiftPressed || !c.canExtractSelected));
        } else if (primary &&
            key == LogicalKeyboardKey.keyT &&
            c.archive != 0 &&
            !c.busy &&
            !c.operations.busy) {
          unawaited(c.testArchive());
        } else if (key == LogicalKeyboardKey.delete && c.canDeleteSelected) {
          unawaited(delete());
        } else if (key == LogicalKeyboardKey.f2 && c.canRenameSelected) {
          unawaited(rename());
        } else if (primary && key == LogicalKeyboardKey.keyA) {
          c.selectAll();
        } else if (primary && key == LogicalKeyboardKey.keyF && !c.isHome) {
          searchFocus.requestFocus();
        } else if (((!mac && keyboard.isAltPressed) || (mac && primary)) &&
            key == LogicalKeyboardKey.arrowUp &&
            !c.isHome) {
          unawaited(mac && keyboard.isShiftPressed ? c.navigate('') : c.up());
        } else if (!mac &&
            keyboard.isAltPressed &&
            key == LogicalKeyboardKey.home &&
            !c.isHome) {
          unawaited(c.navigate(''));
        } else if (primary &&
            key == LogicalKeyboardKey.period &&
            c.operations.busy) {
          unawaited(c.operations.cancel());
        } else if (key == LogicalKeyboardKey.f5 && !c.isHome && !c.busy) {
          unawaited(c.refresh());
        } else if (key == LogicalKeyboardKey.escape && c.operations.busy) {
          unawaited(c.operations.cancel());
        } else if (key == LogicalKeyboardKey.escape && c.busy) {
          unawaited(c.cancelBrowsing());
        } else {
          return KeyEventResult.ignored;
        }
        return KeyEventResult.handled;
      },
      child: child,
    );
  }
}
