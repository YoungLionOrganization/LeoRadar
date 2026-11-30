# LeoRadar design system

The dark Qt Widgets theme is stored in `resources/styles/dark.qss` and embedded
through `resources/leoradar.qrc`. The UI loads it through
`DesignTokens::styleSheet()`; widgets must not maintain independent copies of
the global palette.

## Tokens

- `@COLOR_XX@` placeholders resolve from the centralized token map in
  `src/ui/design_tokens.cpp`.
- `@PX_XX@` placeholders centralize the stylesheet's pixel scale values.
- Add or change a global color or pixel value in the token map and stylesheet
  together. Do not hardcode a new global palette value in an individual page.
- Component-specific geometry that is not part of the global theme may remain
  in the widget layout code.

## Verification

The `ui-design-token-tests` CTest target loads the embedded stylesheet and
checks that required colors are present and no unresolved placeholders remain.
It runs with Qt's offscreen platform plugin in CI.
