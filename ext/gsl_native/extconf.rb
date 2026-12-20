require 'mkmf'
require 'shellwords'

extra_cppflags = ENV.fetch('CPPFLAGS', '').strip
$CPPFLAGS = "#{$CPPFLAGS} #{extra_cppflags}" unless extra_cppflags.empty?

def command_output(cmd, env = nil)
  popen_arg = env ? [env, *cmd] : cmd
  output = IO.popen(popen_arg, &:read)
  return nil unless $?.success?

  output.to_s.strip
rescue Errno::ENOENT
  nil
end

def configure_value(key)
  return nil unless defined?($configure_args) && $configure_args

  value = $configure_args[key]
  return nil if value.nil? || value == true || value == false

  value.to_s
end

def gsl_prefix_pc_dirs(prefix)
  dirs = []
  %w[lib lib64].each do |lib|
    base = File.join(prefix, lib)
    dirs << File.join(base, 'pkgconfig')
    dirs.concat(Dir[File.join(base, '*', 'pkgconfig')])
  end
  dirs.select { |dir| File.directory?(dir) }.uniq
end

# --with-gsl-dir is applied before discovery so pkg-config and gsl-config
# prefer that prefix. dir_config still adds its -I/-L overrides.
def honor_gsl_prefix
  prefix = configure_value('--with-gsl-dir')
  return if prefix.nil? || prefix.empty?

  bin = File.join(prefix, 'bin')
  if File.directory?(bin)
    ENV['PATH'] = [bin, ENV['PATH']].compact.reject(&:empty?).join(File::PATH_SEPARATOR)
  end

  pc_dirs = gsl_prefix_pc_dirs(prefix)
  return if pc_dirs.empty?

  current = ENV['PKG_CONFIG_PATH'].to_s.split(File::PATH_SEPARATOR)
  ENV['PKG_CONFIG_PATH'] = (pc_dirs + current).uniq.join(File::PATH_SEPARATOR)
end

def gsl_pkg_config(arg)
  flag = arg.to_s == 'version' ? '--modversion' : "--#{arg}"
  command_output(['pkg-config', flag, 'gsl'])
end

def gsl_config_output(arg)
  binary = 'gsl-config'
  if RUBY_PLATFORM =~ /mingw/
    command_output(['sh', binary, "--#{arg}"])
  else
    command_output([binary, "--#{arg}"])
  end
end

def gsl_tool_value(arg)
  from_pkg = gsl_pkg_config(arg)
  return from_pkg unless from_pkg.nil?

  gsl_config_output(arg)
end

def gsl_config_arg(arg)
  yield arg_config("--with-gsl-#{arg}") {
    gsl_tool_value(arg)
  }, lambda { |val| puts "checking gsl #{arg}... #{val}"; val }
rescue => err
  abort "*** ERROR: missing required library to compile this module: #{err}"
end

# Function derived from NArray's extconf.rb.
def create_conf_h(file) #:nodoc:
  print "creating #{file}\n"
  File.open(file, 'w') do |hfile|
    header_guard = file.upcase.sub(/\s|\./, '_')

    hfile.puts "#ifndef #{header_guard}"
    hfile.puts "#define #{header_guard}"
    hfile.puts

    # FIXME: Find a better way to do this:
    hfile.puts "#define RUBY_2 1" if RUBY_VERSION >= '2.0'
    hfile.puts "#define RUBY_3 1" if RUBY_VERSION >= '3.0'

    for line in $defs
      line =~ /^-D(.*)/
      match_data = $1.dup

      if match_data.match(/GSL_VERSION*/)
        hfile.printf "#define #{match_data.to_s.split('=').join(' ')}\n"
      else
        hfile.printf "#define %s 1\n", match_data
      end
    end

    hfile.puts
    hfile.puts "#endif"
  end
end

def gsl_def(const, value = nil)
  value = "=#{value}" if value
  $defs << "-D#{const}#{value}"
end

def gsl_have_header(library, header)
  have_library(library) if have_header(header)
end

def gsl_have_library(func)
  have_func(func) if have_library('gsl', func)
end

def gsl_dir_config(target, idir = nil, ldir = idir)
  dir_config(target, idir || $sitearchdir, ldir || $sitearchdir)
end

def gsl_gem_config(target, dir = 'ext')
  path = begin
    require 'rubygems'

    # For some weird reason finding narray and nmatrix headers works with specific
    # functions only. Might need to fix nmatrix/narray to place headers in correct
    # locations?
    if target == 'narray'
      gem 'narray'
      spec = Gem::Specification.find_by_path("#{target}")
      if spec
        ext_dir = File.join(spec.full_gem_path, dir)
        # narray 0.6.1.2 ships narray.h at the gem root, not under ext/
        File.file?(File.join(ext_dir, "#{target}.h")) ? ext_dir : spec.full_gem_path
      end
    else
      gem 'nmatrix'
      spec = Gem::Specification.find_all_by_name("#{target}").compact
      File.join(spec[0].require_path)
    end

  rescue LoadError
  end

  gsl_dir_config(target, path)

  $LOCAL_LIBS += " -l:#{target}.so" if arg_config("--force-link-#{target}")   ||
                                       $CFLAGS.include?('-Wl,--no-undefined') ||
                                       $LDFLAGS.include?('-Wl,--no-undefined')
end

$CFLAGS += ' -Wall -Iinclude'

# Enable gcov coverage when GCOV=1
if ENV['GCOV']
  $CFLAGS += ' --coverage -fprofile-arcs -ftest-coverage'
  $LDFLAGS += ' --coverage'
end

dir_config('gsl')
honor_gsl_prefix

gsl_config_arg(:version) { |version, check|
  gsl_def(:GSL_VERSION, check[version])

  ver = version.split('.').map { |x| x.to_i }

  later = lambda { |other|
    ary = other.split('.').map { |x| x.to_i }

    gte = ver[0] > ary[0] ? true  :
          ver[0] < ary[0] ? false :
          ver[1] > ary[1] ? true  :
          ver[1] < ary[1] ? false :
          ver.size < ary.size ? false :
          ver.size == 3 && ary.size == 3 ? ver[2] >= ary[2] : true

    ary.pop && ary[-1] += 1 if ary.last == 90

    gte && gsl_def("GSL_#{ary.join('_')}_LATER")
  }

  raise 'Ruby/GSL requires gsl-1.15 or later.' unless later['1.15']

  %w[1.15 1.16 2.0 2.1 2.2 2.3 2.4 2.5 2.6 2.7 2.8 2.9].each { |v| later[v] }
}

gsl_config_arg(:cflags) { |cflags, check|
  $CFLAGS += ' ' + check[cflags]
}

gsl_config_arg(:libs) { |libs, check|
  libs.tr!(File::PATH_SEPARATOR, ' ')

  if enable_config('atlas')
    dir_config('cblas')
    dir_config('atlas')

    if have_library('cblas') && have_library('atlas')
      libs.gsub!('-lgslcblas', '-lcblas -latlas')
    end
  end

  $LOCAL_LIBS += ' ' + check[libs]
}

have_func('round')

%w[alf qrngextra rngextra tensor].each { |library|
  gsl_have_header(library, "#{library}/#{library}.h")
}

gsl_have_header('bundle_method', 'gsl/gsl_multimin_fsdf.h')
gsl_have_header('cqp',           'gsl/gsl_cqp.h')
gsl_have_header('jacobi',        'jacobi.h')
gsl_have_header('ndlinear',      'ndlinear/gsl_multifit_ndlinear.h')
gsl_have_header('ool',           'ool/ool_version.h')

gsl_have_library('gsl_eigen_francis')
gsl_have_library('gsl_poly_solve_quartic')

gsl_def(:HAVE_GNU_GRAPH) if find_executable('graph')

external_libs = []
external_libs << 'narray' if ENV['NARRAY']
external_libs << 'nmatrix' if ENV['NMATRIX']

external_libs.each do |library|
  gsl_gem_config(library)
  have_header("#{library}.h")
  have_header("nmatrix_config.h") if library == 'nmatrix'
  have_library(library) if RUBY_PLATFORM =~ /cygwin|mingw/  
end

unless arg_config('--disable-tamu-anova')
  gsl_dir_config('tamu_anova')
  gsl_have_header('tamuanova', 'tamu_anova/tamu_anova.h')
end

have_struct_member('gsl_multifit_fdfsolver', 'J', 'gsl/gsl_multifit_nlin.h')
have_func('gsl_matrix_complex_conjugate', 'gsl/gsl_matrix_complex_double.h')
have_func('gsl_bspline_ncontrol', 'gsl/gsl_bspline.h')

have_func('gsl_sf_mathieu_a_e',  'gsl/gsl_sf_mathieu.h');
have_func('gsl_sf_mathieu_b_e',  'gsl/gsl_sf_mathieu.h');
have_func('gsl_sf_mathieu_ce_e', 'gsl/gsl_sf_mathieu.h');
have_func('gsl_sf_mathieu_se_e', 'gsl/gsl_sf_mathieu.h');
have_func('gsl_sf_mathieu_Mc_e', 'gsl/gsl_sf_mathieu.h');
have_func('gsl_sf_mathieu_Ms_e', 'gsl/gsl_sf_mathieu.h');

have_func('gsl_sf_log1p', 'gsl/gsl_sf_log.h')
have_func('gsl_sf_log1pmx', 'gsl/gsl_sf_log.h')
have_func('gsl_linalg_complex_householder_left', 'gsl/gsl_linalg.h')

# Opt-in address and undefined-behavior instrumentation. Ruby's normal
# optimization flags stay in place; only sanitizer flags are appended.
# Applied after feature tests so those probes are not instrumented.
#
# _FORTIFY_SOURCE is turned off so ASan, not glibc's checked string
# functions, reports an overflow with its location.
#
# Stack instrumentation is off by default, because most Ruby builds use
# __builtin_setjmp, which ASan cannot track, and the stale stack poison it
# leaves causes false reports. Set GSL_SANITIZE_STACK=1 to keep it on when
# Ruby was configured with --with-setjmp-type=_setjmp.
if ENV['GSL_SANITIZE'] == '1'
  $CFLAGS += ' -g -fno-omit-frame-pointer -fsanitize=address,undefined'
  $CFLAGS += ' -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0'
  unless ENV['GSL_SANITIZE_STACK'] == '1'
    cc = RbConfig::CONFIG['CC'].to_s
    cc_bin = cc.shellsplit.first
    cc_version = cc_bin ? command_output([cc_bin, '--version']).to_s : ''
    if cc.match?(/clang/i) || cc_version.match?(/clang/i)
      $CFLAGS += ' -mllvm -asan-stack=0'
    else
      $CFLAGS += ' --param asan-stack=0'
    end
  end
  $LDFLAGS += ' -fsanitize=address,undefined'
end

create_conf_h('gsl_config.h')
create_makefile('gsl_native')
