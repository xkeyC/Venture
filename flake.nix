{
  description = "Venture development environment (Quest emulator)";

  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-unstable";

  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };
      # Monado with the astrbot_vrchat_bridge null-compositor eye tap
      # (XRT_NULL_TAP): every submitted frame's first projection layer is
      # copied to a shared-memory ring an observer can turn into pictures.
      monadoTap = pkgs.monado.overrideAttrs (finalAttrs: prevAttrs: {
        patches = (prevAttrs.patches or []) ++ [ ./patches/0001-null-compositor-frame-tap.patch ];
      });
    in {
      packages.${system} = { default = monadoTap; monado-tap = monadoTap; };
      devShells.${system}.default = pkgs.mkShell {
        packages = with pkgs; [
          clang llvm lld cmake ninja meson python3 git curl unzip zip patchelf pkg-config which file gnupg nasm
          openssl zlib.dev bzip2.dev libidn2
          libGL libGLU vulkan-headers vulkan-loader
          wayland wayland-protocols libxkbcommon libdecor
          xorg.libX11.dev xorg.libXext.dev xorg.libXrandr.dev xorg.libXi.dev
          xorg.libXcursor.dev xorg.libXfixes.dev xorg.libXinerama.dev xorg.libXScrnSaver
          xorg.libxcb.dev alsa-lib.dev libpulseaudio.dev dbus.dev udev libdrm libusb1
          libpng.dev harfbuzz.dev
          monadoTap openxr-loader xvfb-run xorg.xhost procps
        ];

        shellHook = ''
          export SSL_CERT_FILE=/etc/ssl/certs/ca-certificates.crt
          export CURL_CA_BUNDLE=$SSL_CERT_FILE
          export XR_RUNTIME_JSON=${monadoTap}/share/openxr/1/openxr_monado.json
          export XRT_COMPOSITOR_NULL=''${XRT_COMPOSITOR_NULL:-1}
          export XRT_NO_STDIN=1
          export CPATH=${pkgs.libdrm.dev}/include/libdrm''${CPATH:+:$CPATH}
        '';
      };
    };
}
