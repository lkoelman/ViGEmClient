windows = import('windows')

vigemclient_inc = include_directories('include')
vigemclient_src_inc = include_directories('src')
vigemclient_resources = windows.compile_resources('src/ViGEmClient.rc')

vigemclient_lib = static_library(
  'ViGEmClient',
  [
    'src/ViGEmClient.cpp',
    vigemclient_resources,
  ],
  include_directories : [vigemclient_inc, vigemclient_src_inc],
  dependencies : [cpp.find_library('setupapi')],
  install : false,
)

vigemclient_dep = declare_dependency(
  link_with : vigemclient_lib,
  include_directories : vigemclient_inc,
  dependencies : [cpp.find_library('setupapi')],
)
