/* C xác thực tài khoản trên /play. Bản lab riêng dùng dữ liệu mẫu. */
(function () {
  "use strict";
  const $ = (id) => document.getElementById(id);
  function error(form, message) {
    $(form + "-error").textContent = message;
    $(form + "-error").hidden = !message;
  }
  window.Auth = {
    loginError: (message) => error("login", message),
    init: function (onLogin) {
      let pending = false;
      ["login", "register"].forEach(function (name) {
        $(name + "-form").addEventListener("submit", async function (event) {
          event.preventDefault();
          if (pending) return;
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
          if (window.AccountAPI) {
            const password = $(name + "-password").value;
            const bytes = (text) => new TextEncoder().encode(text).length;
            if (
              bytes(username) > 31 ||
              password.length < 6 ||
              bytes(password) > 128
            ) {
              error(
                name,
                "Tên tối đa 31 byte. Mật khẩu từ 6 ký tự đến 128 byte.",
              );
              return;
            }
            const button = event.currentTarget.querySelector("button");
            pending = button.disabled = true;
            try {
              const profile = await AccountAPI(name, username, password);
              Auth.reset();
              onLogin(profile);
            } catch (e) {
              const messages = {
                400: "Kiểm tra lại tên và mật khẩu.",
                401: "Tên tài khoản hoặc mật khẩu không đúng.",
                409:
                  name === "register"
                    ? "Tên tài khoản đã tồn tại."
                    : "Tài khoản đang đăng nhập ở nơi khác.",
                503: "Máy chủ đã đầy. Vui lòng thử lại sau.",
              };
              error(
                name,
                messages[e.status] || "Không thể đăng nhập. Vui lòng thử lại.",
              );
            } finally {
              pending = button.disabled = false;
            }
            return;
          }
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
