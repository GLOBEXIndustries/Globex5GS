# Copyright (C) 2019 by Sukchan Lee <acetcom@gmail.com>

# This file is part of Open5GS.

# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU Affero General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

systemd_conf_in = '''
    globex5gs-mmed.service
    globex5gs-sgwcd.service
    globex5gs-smfd.service
    globex5gs-amfd.service
    globex5gs-sgwud.service
    globex5gs-upfd.service
    globex5gs-hssd.service
    globex5gs-pcrfd.service
    globex5gs-nrfd.service
    globex5gs-scpd.service
    globex5gs-seppd.service
    globex5gs-ausfd.service
    globex5gs-udmd.service
    globex5gs-pcfd.service
    globex5gs-nssfd.service
    globex5gs-bsfd.service
    globex5gs-udrd.service
    globex5gs-eird.service
'''.split()

if host_system == 'linux'
    systemd_conf_in += ['globex5gs-trusted-land.service']
endif

foreach file : systemd_conf_in
    configure_file(
            input : file + '.in',
            output : file,
            configuration : conf_data)
endforeach

systemd_conf = '''
    99-globex5gs.netdev
    99-globex5gs.network
'''.split()

foreach file : systemd_conf
    configure_file(
            input : file,
            output : file,
            configuration : conf_data)
endforeach
