(function () {
  var box = document.getElementById("boot-error");
  var detail = document.getElementById("boot-error-detail");
  var hintEl = document.getElementById("boot-error-hint");
  var diagEl = document.getElementById("boot-diag-body");
  var diagBox = document.getElementById("boot-diag");
  var startedAt = Date.now();
  var shown = false;
  var lastError = "";

  function meta(name) {
    var element = document.querySelector('meta[name="' + name + '"]');
    return element ? element.getAttribute("content") : "—";
  }

  function graphics() {
    var canvas = document.createElement("canvas");
    var result = { webgl2: false, webgl: false };
    try {
      result.webgl2 = !!(canvas.getContext && canvas.getContext("webgl2"));
      result.webgl = result.webgl2 || !!(canvas.getContext && canvas.getContext("webgl"));
    } catch (error) {
      result.error = String(error && error.message);
    }
    return result;
  }

  function failedResources() {
    var list = [];
    try {
      var entries = performance.getEntriesByType("resource") || [];
      for (var i = 0; i < entries.length; i++) {
        var entry = entries[i];
        var status = entry.responseStatus;
        if (status && status >= 400) list.push(entry.name + " → HTTP " + status);
      }
    } catch (error) {
      return ["niedostępne / unavailable"];
    }
    return list;
  }

  function diagnostics() {
    var gl = graphics();
    var resources = failedResources();
    return [
      "build: " + meta("b2d-build"),
      "mode: " + meta("b2d-mode"),
      "base: " + meta("b2d-base"),
      "url: " + window.location.href,
      "time: " + new Date().toISOString(),
      "boot: " + (Date.now() - startedAt) + " ms",
      "protocol: " + window.location.protocol,
      "secureContext: " + String(window.isSecureContext),
      "crossOriginIsolated: " + String(window.crossOriginIsolated),
      "userAgent: " + navigator.userAgent,
      "viewport: " + window.innerWidth + "x" + window.innerHeight + " @" + (window.devicePixelRatio || 1),
      "webgl2: " + String(gl.webgl2) + " · webgl: " + String(gl.webgl),
      "canvas: " + String(!!document.querySelector("#game-container canvas")),
      "resources: " + (resources.length ? resources.join(" | ") : "brak błędów"),
      "error: " + (lastError || "—")
    ].join("\n");
  }

  function render() {
    if (diagEl) diagEl.textContent = diagnostics();
  }

  function fail(message, hint, stack) {
    lastError = stack || message || lastError;
    if (detail && message) detail.textContent = message;
    if (hintEl && hint) hintEl.textContent = hint;
    if (shown) {
      render();
      return;
    }
    shown = true;
    box.classList.add("on");
    var status = document.getElementById("status");
    if (status) status.textContent = "błąd startu / boot error";
    render();
    if (diagBox) diagBox.open = true;
  }

  function probe(url) {
    if (!url || typeof fetch !== "function") return;
    fetch(url, { cache: "no-store" })
      .then(function (response) {
        var type = response.headers.get("content-type") || "brak";
        fail(
          "Moduł " + url + " → HTTP " + response.status + ", content-type: " + type,
          response.ok
            ? "Serwer odpowiada, ale przeglądarka odrzuciła moduł — sprawdź, czy podgląd nie jest osadzony w iframe bez dostępu do sieci. Otwórz adres w nowej karcie."
            : "Serwer nie zwrócił modułu. Sprawdź base path w konfiguracji hostingu i uruchom npm run build ponownie."
        );
      })
      .catch(function (error) {
        fail(
          "Moduł " + url + " jest nieosiągalny (" + error.message + ")",
          "Brak połączenia z serwerem albo zła ścieżka bazowa. Sprawdź, czy pliki z dist/ są pod tym adresem."
        );
      });
  }

  function copyDiagnostics() {
    var text = diagnostics();
    var done = function () {
      var button = document.getElementById("boot-copy");
      if (!button) return;
      var label = button.querySelector("[data-pl]");
      if (!label) return;
      label.textContent = "Skopiowano";
      label.dataset.pl = "Skopiowano";
      setTimeout(function () {
        label.textContent = "Kopiuj diagnostykę";
        label.dataset.pl = "Kopiuj diagnostykę";
      }, 1600);
    };
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(done, done);
      return;
    }
    var area = document.createElement("textarea");
    area.value = text;
    document.body.appendChild(area);
    area.select();
    try {
      document.execCommand("copy");
    } catch (error) {
      void error;
    }
    document.body.removeChild(area);
    done();
  }

  function downloadDiagnostics() {
    var blob = new Blob([diagnostics()], { type: "text/plain;charset=utf-8" });
    var url = URL.createObjectURL(blob);
    var link = document.createElement("a");
    link.href = url;
    link.download = "b2d-diagnostics.txt";
    document.body.appendChild(link);
    link.click();
    document.body.removeChild(link);
    setTimeout(function () {
      URL.revokeObjectURL(url);
    }, 2000);
  }

  var retry = document.getElementById("boot-retry");
  if (retry) {
    retry.addEventListener("click", function () {
      var url = new URL(window.location.href);
      url.searchParams.set("reload", String(Date.now()));
      window.location.replace(url.toString());
    });
  }
  var copy = document.getElementById("boot-copy");
  if (copy) copy.addEventListener("click", copyDiagnostics);
  var download = document.getElementById("boot-download");
  if (download) download.addEventListener("click", downloadDiagnostics);
  if (diagBox)
    diagBox.addEventListener("toggle", function () {
      if (diagBox.open) render();
    });

  window.__b2dBootFail = fail;
  window.__b2dProbe = probe;
  window.__b2dDiagnostics = diagnostics;

  window.addEventListener(
    "error",
    function (event) {
      var target = event.target;
      if (target && target.tagName === "SCRIPT") {
        fail("Nie udało się załadować modułu: " + (target.src || "nieznany"));
        probe(target.src);
        return;
      }
      if (event.message) fail(event.message, undefined, event.error && event.error.stack);
    },
    true
  );

  window.addEventListener("unhandledrejection", function (event) {
    var reason = event.reason;
    fail(String((reason && reason.message) || reason), undefined, reason && reason.stack);
  });

  setTimeout(function () {
    var canvas = document.querySelector("#game-container canvas");
    if (!canvas) {
      fail(
        "Brak canvasu po 8 s — moduł gry nie wykonał się.",
        "Otwórz diagnostykę niżej i sprawdź pierwszą pozycję resources. Najczęściej to zły base path albo brak zależności."
      );
    }
  }, 8000);
})();
