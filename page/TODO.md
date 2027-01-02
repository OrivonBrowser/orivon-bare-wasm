# Open points of the page's add-ons

- **Two versions of `hyperdht` in one page become one.** The first copy found stands in for every import of the name (`asInNode`, `plugin/page.js`), so a
  `hyperswarm` that brings an older one runs over the app's. Nothing says so. At least a warning where the versions differ.
- **Two timers due together run in one task while the tab is hidden** (`clock.cjs`), so the promises of the first run after the second. Node and a seen page run
  them between. One message of the Worker for each timer would do.
- **`clearTimeout` walks every waiting timer in a plain page**, where a handle is a number: 111 us with 10,000 waiting. Ask `waiting` for the handle first.
