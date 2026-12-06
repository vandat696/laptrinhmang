/* Frontend demo only: no credentials are stored or authenticated here. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);
  function error(form, message) {
    $(form + "-error").textContent = message;
    $(form + "-error").hidden = !message;
  }
  window.Auth = {
    init: function (onLogin) {
      ["login", "register"].forEach(function (name) {
        $(name + "-form").addEventListener("submit", function (event) {
          event.preventDefault();
          const username = $(name + "-username").value.trim();
          error(name, "");
          if (!/^[\p{L}\p{N}_-]{3,24}$/u.test(username)) {
            error(name, "Tên tài khoản gồm 3–24 chữ, số, dấu _ hoặc -.");
            return;
          }
          if (
            name === "register" &&
            $("register-password").value !== $("register-confirm").value
          ) {
            error(name, "Mật khẩu nhập lại chưa khớp.");
            return;
          }
          // Replace this handoff with the C account API when it is available.
          $(name + "-form").reset();
          onLogin({ name: username, rank: 18, score: 42 });
        });
      });
    },
    reset: function () {
      ["login", "register"].forEach(function (name) {
        $(name + "-form").reset();
        error(name, "");
      });
    },
  };
})();
