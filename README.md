# MiModGrafico

AML file redirector for GTA San Andreas Android.

GitHub Actions builds libs/armeabi-v7a/libMiModGrafico.so and uploads it as MiModGrafico-ARMv7.

The mod creates files/MiModGrafico/{logs,texdb,data,shaders,textures}. Keep replacement files under the same relative path requested by the game.

AML headers are copied from AndroidModLoader/AndroidModLoader, template_of_mod/mod. That upstream directory does not contain isautils.h; this code does not require it. Transitive headers iaml.h, interface.h and icfg.h are included.

PLT hooks only intercept symbols imported by libGTASA.so; they cannot catch private loaders or imports from other libraries. PLT redirection does not bypass Android filesystem permissions.
