#!/bin/bash
# Copyright 2026 Valerio Messina
# mkDeb.sh is part of XNEdit multi-purpose text editor
# XNEdit is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 2 of the License, or
# (at your option) any later version.
#
# XNEdit is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with XNEdit. If not, see <http://www.gnu.org/licenses/>.

# mkDeb.sh: generate a DEB package for XNEdit
# Syntax: $ mkDep.sh -s|-i [-k]
#                    -s|-i script mode assume YES, interactive mode ASK
#                    -k keep DEB binary tree directories

ver="2026-11-29"
echo "mkDeb.sh v$ver generate a DEB package for XNEdit Copyright 2026 V.Messina"

if (test "$1" != "-i" && test "$1" != "-s") then
   echo "Syntax: $ mkDeb.sh -i|s [-k]"
   echo "                   -i|s interactive mode ASK, script mode assume YES"
   echo "                   -k keep DEB binary tree directories"
   exit
fi

echo -n "Checking deps packages ... "
flag=0 # check for script deps
for extCmd in tr uname getconf dirname realpath awk sed grep ; do
   exist=`which $extCmd 2> /dev/null`
   if (test "$exist" = "") then
      echo "Required external dependancy: "\"$extCmd\"" unsatisfied!"
      flag=1
      if (test "$extCmd" = "debuild") then
         echo "'debuild' is contained in package: 'devscripts'"
         echo "Install it with:   \$ sudo apt install devscripts"
      fi
   fi
done
if (test "$flag" = 1) then
   echo "ERROR: Install the required packages and retry. Exit"
   exit
fi

# check for packaging deps: devscripts(debuild), cme
flag=0 # check for deb creation deps
for extCmd in dpkg debuild cme ; do
   exist=`which $extCmd 2> /dev/null`
   if (test "$exist" = "") then
      echo "Required external dependancy: "\"$extCmd\"" unsatisfied!"
      flag=1
      if (test "$extCmd" = "debuild") then
         echo "'debuild' is contained in package: 'devscripts'"
         echo "Install it with:   \$ sudo apt install devscripts"
      fi
   fi
done
if (test "$flag" = 1) then
   echo "ERROR: Install the required packages and retry. Exit"
   exit
fi

# check for build deps on Debian 13
# sudo apt install libx11-dev libxft-dev libxrender-dev libfontconfig-dev libmotif-dev libpcre3-dev bison
flag=0 # check for build deps
for pkg in libx11-dev libxft-dev libxrender-dev libfontconfig-dev libmotif-dev libpcre3-dev bison ; do
   exist=`dpkg-query -W -f='${Status}\n' $pkg | grep "install ok installed"`
   if (test "$exist" = "") then
      echo "Required external dependancy: "\"$pkg\"" unsatisfied!"
      flag=1
   fi
done
if (test "$flag" = 1) then
   echo "ERROR: Install the required packages and retry. Exit"
   exit
fi

# runtime deps fix: libxft2(Xft) libx11-6(Xcorelib) libmotif-common libfontconfig1
# runtime deps opt: libxm4 libxt6t64 libxmu6 libxext6 libxau6 libxdmcp6 libxcb1 libfreetype6 libxrender1 libexpat1
# runtime deps oth: libICE libSM libuuid libjpeg libpng16 libz libbz2 libm
flag=0 # check for runtime deps
for pkg in libxft2 libx11-6 libmotif-common libfontconfig1 libxm4 libxt6t64 libxmu6 libxext6 libxau6 libxdmcp6 libxcb1 libfreetype6 libxrender1 libexpat1 ; do
   exist=`dpkg-query -W -f='${Status}\n' $pkg | grep "install ok installed"`
   if (test "$exist" = "") then
      echo "Required external dependancy: "\"$pkg\"" unsatisfied!"
      flag=1
   fi
done
if (test "$flag" = 1) then
   echo "ERROR: Install the required packages and retry. Exit"
   exit
fi
echo Done


## Prepare variables
# Find out distro version
if [ `uname` != "Linux" ] ; then
   echo "ERROR: this script work only on Linux"
   exit 1
fi
if [ -f /etc/os-release ]; then
   # freedesktop.org and systemd
   . /etc/os-release
   OS=$ID # debian
   OSVER=$VERSION_ID # 13
   CODENAME=$VERSION_CODENAME # trixie
elif type lsb_release >/dev/null 2>&1; then
   # linuxbase.org
   OS=$(lsb_release -si | tr [:upper:] [:lower:]) # debian
   OSVER=$(lsb_release -sr) # 13
elif [ -f /etc/debian_version ]; then
   # Older Debian/Ubuntu/etc.
   OS=debian
   OSVER=$(cat /etc/debian_version)
elif [ -f /etc/lsb-release ]; then
   # For some versions of Debian/Ubuntu without lsb_release command
   . /etc/lsb-release
   OS=$DISTRIB_ID
   OSVER=$DISTRIB_RELEASE
else
   # Fall back to uname, e.g. "Linux <version>", also works for BSD, etc.
   OS=$(uname -s)
   OSVER=$(uname -r)
fi

# Check if it is Debian, Ubuntu or MintDebianEdition
if [ "$OS" != "debian" ] && [ "$OS" != "Ubuntu" ] && [ "$OS" != "LMDE" ]; then
   echo "ERROR: this script work only on Debian, Ubuntu or LMDE."
   exit 1
fi

# Get architecture type
CPU=$(uname -m)
BIT=$(getconf LONG_BIT)
case $CPU in # add other Debian supported architectures
   x86_64)
      ARCH=amd64
      ;;
   i686)
      ARCH=i386
      ;;
   armv7l)
      ARCH=armhf
      ;;
   aarch64)
      ARCH=arm64
      ;;
   riscv64)
      ARCH=riscv64
      ;;
   ppc64le)
      ARCH=ppc64el
      ;;
   s390x)
      ARCH=s390x
      ;;
   *)
      echo "ERROR: This script cannot work on $CPU $BIT architecture"
      exit 1
esac

scrpath=`dirname $0`
scrpath=`realpath $scrpath`

DISTR=deb
MANT="Valerio Messina <efa@iol.it>"

# Get version number
#VERSION="1.6.3" # better get from sources
VERSION=`grep NEditVersion $scrpath/../../source/help_data.h | awk -F'"' '{print $2}' | sed 's/XNEdit //' | sed 's/\\\n.*//'`
if (test "$VERSION" = "") then
   VERSION=`grep XNEDIT_VERSION $scrpath/../../source/version.h | awk -F'"' '{print $2}' | awk -F' ' '{print $3"-"$4}'`
fi
PKG=xnedit_${VERSION}-${DISTR}${OSVER}_${ARCH}

echo "OS      : $OS"
echo "OSVER   : $OSVER"
echo "CODENAME: $CODENAME"
echo "CPU     : $CPU"
echo "BIT     : $BIT"
echo "ARCH    : $ARCH"
echo "DISTR   : $DISTR"
echo "MANT    : $MANT"
echo "VERSION : $VERSION"
echo "PKG     : ${PKG}"
echo "scrpath : $scrpath"
if (test "$1" = "-i") then
   read -p "Generate DEB package?"
fi


## Build DEB file
#echo "Packaging for Debian 13 Trixie..."
# Deb spec: https://manpages.debian.org/unstable/dpkg-dev/deb.5.en.html
# ├── DEBIAN
# │   ├── control
# │   ├── postinst
# │   └── postrm
# └── usr
#     ├── bin
#     │   ├── xnc
#     │   └── xnedit
#     └── share
#         ├── applications
#         │   └── xnedit.desktop
#         ├── doc
#         │   └── xnedit
#         │       └── copyright
#         ├── icons
#         │   └── hicolor
#         │       └── 96x96
#         │           └── apps
#         │               └── xnedit.png
#         ├── man
#         │   └── man1
#         │       ├── xnc.1.gz
#         │       └── xnedit.1.gz
#         ├── menu
#         │   └── xnedit
#         └── pixmaps
#             └── xnedit.xpm
# 16 directories, 12 files

# Make folder for xnedit
sudo rm -rf ${PKG}
mkdir ${PKG}
cd ${PKG} # to pkg root

# Build DEB directory structure
mkdir -p DEBIAN
mkdir -p usr/bin
mkdir -p usr/share/applications
mkdir -p usr/share/doc/xnedit
mkdir -p usr/share/icons/hicolor/96x96/apps
mkdir -p usr/share/man/man1
mkdir -p usr/share/menu
mkdir -p usr/share/pixmaps
chmod -R 0755 usr/bin
chmod -R 0755 usr/share/applications
chmod -R 0755 usr/share/doc/xnedit
chmod -R 0755 usr/share/icons/hicolor/96x96/apps
chmod -R 0755 usr/share/man/man1
chmod -R 0755 usr/share/menu
chmod -R 0755 usr/share/pixmaps

## Copy files
# Copy binaries
cp $scrpath/../../source/xnedit usr/bin
chmod 0755 usr/bin/xnedit
cp $scrpath/../../source/xnc usr/bin
chmod 0755 usr/bin/xnc

# Copy icons
cp $scrpath/../desktop/xnedit.png usr/share/icons/hicolor/96x96/apps
chmod 0644 usr/share/icons/hicolor/96x96/apps/xnedit.png
cp $scrpath/../desktop/xnedit.xpm usr/share/pixmaps
chmod 0644 usr/share/pixmaps/xnedit.xpm

# Man page has to be compressed at maximum and without timestamp
gzip -9 -n < $scrpath/../../doc/xnedit.man > $scrpath/xnedit.1.gz
gzip -9 -n < $scrpath/../../doc/xnc.man > $scrpath/xnc.1.gz
# Copy man
mv $scrpath/xnedit.1.gz usr/share/man/man1
chmod 0644 usr/share/man/man1/xnedit.1.gz
mv $scrpath/xnc.1.gz usr/share/man/man1
chmod 0644 usr/share/man/man1/xnc.1.gz

## Add DEB files
# Create menu
# see https://www.debian.org/doc/packaging-manuals/menu.html/ch3.html
echo '?package(xnedit):\
   needs="X11"\
   section="Applications/Editors"\
   hints="Big,Expert,Featureful"\
   title="XNEdit 1.6.3"\
   command="/usr/bin/xnedit"\
   icon="/usr/share/pixmaps/xnedit.xpm"' > usr/share/menu/xnedit
chmod 0644 usr/share/menu/xnedit

# Create Desktop entry
# see https://wiki.freedesktop.org/Specifications/desktop-entry-spec/
echo '[Desktop Entry]
Version=1.5
Encoding=UTF-8
Type=Application
Name=XNEdit "Nirvana Text Editor"
Name[en]=XNEdit "Nirvana Text Editor"
GenericName=Text Editor
GenericName[en]=Text Editor
Comment=A fast and classic X11 text editor, based on NEdit, with full unicode support and antialiased text rendering
Exec=xnc -tabbed %F
TryExec=xnc
Icon=xnedit
Categories=Development;TextEditor
MimeType=text/plain;
Keywords=Text;Editor;Plaintext;Write;
StartupNotify=no
Terminal=false
Actions=new-window;new-document;

[Desktop Action new-window]
Name=New Window
Name[af]=Nuwe venster
Name[ar]=نافذة جديدة
Name[be]=Новае акно
Name[bg]=Нов прозорец
Name[ca]=_Finestra nova
Name[ca@valencia]=_Finestra nova
Name[cs]=Nové okno
Name[da]=Nyt vindue
Name[de]=Neues Fenster
Name[el]=Νέο παράθυρο
Name[en_GB]=New Window
Name[eo]=Nova fenestro
Name[es]=Ventana nueva
Name[eu]=Leiho berria
Name[fa]=پنجره جدید
Name[fi]=Uusi ikkuna
Name[fr]=Nouvelle fenêtre
Name[fur]=Gnûf barcon
Name[gd]=Uinneag ùr
Name[gl]=_Xanela nova
Name[he]=חלון חדש
Name[hr]=Novi prozor
Name[hu]=Új ablak
Name[id]=Jendela Baru
Name[is]=Nýr gluggi
Name[it]=Nuova finestra
Name[ja]=新しいウィンドウ
Name[kk]=Жаңа терезе
Name[ko]=새 창
Name[lt]=Naujas langas
Name[lv]=Jauns logs
Name[ml]=പുതിയ ജാലകം
Name[nb]=Nytt vindu
Name[ne]=नयाँ सञ्झ्याल
Name[nl]=Nieuw venster
Name[oc]=Novèla fenèstra
Name[pa]=ਨਵੀਂ ਵਿੰਡੋ
Name[pl]=Nowe okno
Name[pt]=Nova janela
Name[pt_BR]=Nova janela
Name[ro]=Fereastră nouă
Name[ru]=Создать окно
Name[sk]=Nové okno
Name[sl]=Novo okno
Name[sr]=Нови прозор
Name[sr@latin]=Novi prozor
Name[sv]=Nytt fönster
Name[th]=หน้าต่างใหม่
Name[tr]=Yeni Pencere
Name[uk]=Створити вікно
Name[vi]=Cửa sổ mới
Name[zh_CN]=新建窗口
Name[zh_TW]=新增視窗
Exec=xnc -untabbed

[Desktop Action new-document]
Name=New Document
Name[af]=Nuwe dokument
Name[ar]=مستند جديد
Name[be]=Новы дакумент
Name[bg]=Нов документ
Name[ca]=Crea un document nou
Name[ca@valencia]=Crea un document nou
Name[cs]=Nový dokument
Name[da]=Nyt dokument
Name[de]=Neues Dokument
Name[el]=Νέο έγγραφο
Name[en_GB]=New Document
Name[eo]=Nova dokumento
Name[es]=Documento nuevo
Name[eu]=Dokumentu berria
Name[fa]=سند جدید
Name[fi]=Uusi asiakirja
Name[fr]=Nouveau document
Name[fur]=Gnûf document
Name[gd]=Sgrìobhainn ùr
Name[gl]=Novo documento
Name[he]=מסמך חדש
Name[hr]=Novi dokument
Name[hu]=Új dokumentum
Name[id]=Dokumen Baru
Name[is]=Nýtt skjal
Name[it]=Nuovo documento
Name[ja]=新しいドキュメント
Name[kk]=Жаңа құжат
Name[ko]=새 문서
Name[lt]=Naujas dokumentas
Name[lv]=Jauns dokuments
Name[ml]=പൂതിയ രേഖ
Name[nb]=Nytt dokument
Name[ne]=नयाँ कागजात
Name[nl]=Nieuw document
Name[oc]=Novèl document
Name[pa]=ਨਵਾਂ ਡੌਕੂਮੈਂਟ
Name[pl]=Nowy dokument
Name[pt]=Novo documento
Name[pt_BR]=Novo documento
Name[ro]=Document nou
Name[ru]=Создать документ
Name[sk]=Nový dokument
Name[sl]=Nov dokument
Name[sr]=Нови документ
Name[sr@latin]=Novi dokument
Name[sv]=Nytt dokument
Name[th]=เอกสารใหม่
Name[tr]=Yeni Belge
Name[uk]=Створити документ
Name[vi]=Tài liệu mới
Name[zh_CN]=新建文档
Name[zh_TW]=新增文件
Exec=xnc -tabbed' > usr/share/applications/xnedit.desktop
chmod 0644 usr/share/applications/xnedit.desktop

# Make copyright file
echo "Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Source: https://github.com/unixwork/xnedit
Upstream-Name: XNEdit
Upstream-Contact: Olaf Wintermann <olaf.wintermann@gmail.com>

Files:
 *
Copyright: (C) 2026 Olaf Wintermann <olaf.wintermann@gmail.com>

License: GPL-2+
 This program is free software; you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation; either version 2 of the License, or
 (at your option) any later version.
 .
 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.
 .
 You should have received a copy of the GNU General Public License
 along with this package; if not, see &lt;https://www.gnu.org/licenses/&gt;.
Comment:
 On Debian systems, the full text of the GNU General Public License
 version 2 can be found in the file '/usr/share/common-licenses/GPL-2" > usr/share/doc/xnedit/copyright
chmod 0644 usr/share/doc/xnedit/copyright


# Estimate package size
SIZE="$(du -s --apparent-size usr | awk '{print $1}')"
echo "SIZE    : $SIZE kB"

# Make control file
# see https://www.debian.org/doc/debian-policy/ch-controlfields.html
echo "Package: xnedit
Version: ${VERSION}-1
Section: Editors
Priority: optional
Architecture: ${ARCH}
Depends: libx11-6, libxft2, libmotif-common, libfontconfig1
Recommends: fonts-noto-mono, fonts-dejavu-mono
Installed-Size: ${SIZE}
Maintainer: ${MANT}
Description: A fast and classic X11 text editor, based on NEdit, with full unicode support and antialiased text rendering
Homepage: https://www.unixwork.de/xnedit/
Build-Depends: debhelper-compat (= 13), build-essential, pkgconf, libmotif-dev
Standards-Version: 3.9.4" > DEBIAN/control

# Make post install script
echo '#!/bin/sh
set -e
if [ "$1" = "configure" ] && [ -x "`which update-menus 2>/dev/null`" ]; then
   update-menus
fi' > DEBIAN/postinst
chmod 0755 DEBIAN/postinst

# Make post removal script
echo '#!/bin/sh
set -e
if [ -x "`which update-menus 2>/dev/null`" ]; then update-menus ; fi' > DEBIAN/postrm
chmod 0755 DEBIAN/postrm


# Root has to be the owner of all files
sudo chown -R root:root *

# Make XNEdit DEB package
cd .. # to $scrpath
rm -f ${PKG}.deb
dpkg-deb --root-owner-group --build ${PKG}
echo "==> ${PKG}.deb"
echo ""

# Clean
if (test "$2" = "-k") then { exit 0 ; } fi
echo Cleaning temp files...
sudo rm -R ${PKG}

exit 0
