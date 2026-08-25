/* ------------------------------------------------------------------
   birdbox documentation - shared behaviour

   Four small things, no framework:
     1. the mobile sidebar toggle
     2. the light/dark override (system setting wins until you choose)
     3. the "on this page" list, built from the headings and highlighted
        as you scroll
     4. checkbox state for the build guide, kept in this browser
   ------------------------------------------------------------------ */
(function () {
  "use strict";

  /* localStorage throws in some privacy modes. Nothing here is important
     enough to take the whole page down with it. */
  function store(key, value) {
    try {
      if (value === undefined) return localStorage.getItem(key);
      localStorage.setItem(key, value);
    } catch (e) {}
    return null;
  }

  /* ---- 1. sidebar --------------------------------------------- */
  var menuBtn = document.getElementById("menuBtn");
  var sidebar = document.querySelector(".sidebar");
  if (menuBtn && sidebar) {
    menuBtn.addEventListener("click", function () {
      var open = sidebar.classList.toggle("open");
      menuBtn.setAttribute("aria-expanded", open ? "true" : "false");
    });
    sidebar.addEventListener("click", function (e) {
      if (e.target.tagName === "A") sidebar.classList.remove("open");
    });
  }

  /* ---- 2. theme ----------------------------------------------- */
  var themeBtn = document.getElementById("themeBtn");
  var saved = store("birdbox-theme");
  if (saved === "dark" || saved === "light") {
    document.documentElement.setAttribute("data-theme", saved);
  }
  if (themeBtn) {
    themeBtn.addEventListener("click", function () {
      var root = document.documentElement;
      var dark =
        root.getAttribute("data-theme") === "dark" ||
        (!root.getAttribute("data-theme") &&
          window.matchMedia("(prefers-color-scheme: dark)").matches);
      var next = dark ? "light" : "dark";
      root.setAttribute("data-theme", next);
      store("birdbox-theme", next);
    });
  }

  /* ---- 3. on this page ---------------------------------------- */
  var toc = document.querySelector(".onthispage");
  if (toc) {
    var heads = [].slice.call(
      document.querySelectorAll("article h2[id], article h3[id]")
    );
    if (heads.length < 2) {
      toc.remove();
    } else {
      var ul = document.createElement("ul");
      heads.forEach(function (h) {
        var li = document.createElement("li");
        if (h.tagName === "H3") li.className = "lvl3";
        var a = document.createElement("a");
        a.href = "#" + h.id;
        a.textContent = (h.textContent || "").replace(/^#\s*/, "").trim();
        li.appendChild(a);
        ul.appendChild(li);
        h.insertAdjacentHTML(
          "afterbegin",
          '<a class="anchor" href="#' + h.id + '" aria-label="Link to this section">#</a>'
        );
      });
      toc.appendChild(ul);

      var links = [].slice.call(toc.querySelectorAll("a"));
      var mark = function () {
        var best = 0;
        for (var i = 0; i < heads.length; i++) {
          if (heads[i].getBoundingClientRect().top < 120) best = i;
        }
        links.forEach(function (a, i) {
          a.classList.toggle("active", i === best);
        });
      };
      var ticking = false;
      window.addEventListener(
        "scroll",
        function () {
          if (ticking) return;
          ticking = true;
          window.requestAnimationFrame(function () {
            mark();
            ticking = false;
          });
        },
        { passive: true }
      );
      mark();
    }
  }

  /* ---- 4. build-guide checkboxes ------------------------------ */
  var boxes = [].slice.call(
    document.querySelectorAll("ul.todo input[type=checkbox]")
  );
  if (boxes.length) {
    var KEY = "birdbox-build-progress";
    var fill = document.getElementById("barfill");
    var num = document.getElementById("barnum");

    function paint() {
      var n = boxes.filter(function (b) {
        return b.checked;
      }).length;
      if (fill) fill.style.width = (n / boxes.length) * 100 + "%";
      if (num) num.textContent = n + " of " + boxes.length + " done";
    }
    function save() {
      store(
        KEY,
        JSON.stringify(
          boxes
            .filter(function (b) {
              return b.checked;
            })
            .map(function (b) {
              return b.id;
            })
        )
      );
    }
    try {
      JSON.parse(store(KEY) || "[]").forEach(function (id) {
        var el = document.getElementById(id);
        if (el) el.checked = true;
      });
    } catch (e) {}
    boxes.forEach(function (b) {
      b.addEventListener("change", function () {
        save();
        paint();
      });
    });
    var reset = document.getElementById("resetChecks");
    if (reset) {
      reset.addEventListener("click", function () {
        boxes.forEach(function (b) {
          b.checked = false;
        });
        save();
        paint();
      });
    }
    paint();
  }
})();
