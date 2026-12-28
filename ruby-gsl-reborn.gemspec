# -*- encoding: utf-8 -*-
require File.expand_path('lib/gsl/version', __dir__)

Gem::Specification.new do |s|
  s.name = 'ruby-gsl-reborn'
  s.version = GSL::RUBY_GSL_VERSION

  s.require_paths = %w(lib)
  s.authors = ['Yoshiki Tsunesada', 'David MacMahon', 'Jens Wille', 'Daniel Mendler']
  s.summary = 'Ruby interface to the GNU Scientific Library - maintained drop-in fork of the gsl gem, builds on modern Ruby'
  s.description = 'The gsl gem has not been updated since 2017. ruby-gsl-reborn is a maintained drop-in fork of SciRuby/rb-gsl, a Ruby interface to the GNU Scientific Library, that builds and is tested on modern Ruby (3.2-3.4) against GNU GSL. Install this gem, require "gsl", and use the GSL module unchanged.'
  s.email = 'mail@daniel-mendler.de'
  s.extensions = Dir['ext/**/extconf.rb']
  s.extra_rdoc_files = Dir['**/*.rdoc'].reject { |path|
    path.start_with?('tmp/', 'pkg/', 'coverage/', 'coverage-c/')
  }
  s.files = `git ls-files -z`.split("\x0").reject do |path|
    path.start_with?('.github/', 'coverage/', 'coverage-c/', 'pkg/', 'tmp/') ||
      path == '.travis.yml' ||
      path.include?('.dSYM/') ||
      path.end_with?('.o', '.so', '.bundle', '.gem', '.gcda', '.gcno', '.gcov', '.info')
  end
  s.homepage = 'https://github.com/cardmagic/ruby-gsl-reborn'
  s.licenses = ['GPL-2.0']
  s.metadata = {
    'homepage_uri' => 'https://github.com/cardmagic/ruby-gsl-reborn',
    'source_code_uri' => 'https://github.com/cardmagic/ruby-gsl-reborn',
    'bug_tracker_uri' => 'https://github.com/cardmagic/ruby-gsl-reborn/issues',
    'changelog_uri' => 'https://github.com/cardmagic/ruby-gsl-reborn/blob/main/CHANGELOG.md',
    'documentation_uri' => 'https://www.rubydoc.info/gems/ruby-gsl-reborn',
    'allowed_push_host' => 'https://rubygems.org',
    'rubygems_mfa_required' => 'true'
  }
  s.rdoc_options = ['--title', "Ruby/GSL (#{GSL::RUBY_GSL_VERSION})", '--charset', 'UTF-8', '--line-numbers', '--all', '--main', 'index.rdoc', '--root', 'rdoc']
  s.required_ruby_version = '>= 1.9.3'
  s.requirements = ['GSL (http://www.gnu.org/software/gsl/)']

  s.post_install_message = %{
    #{s.name} can be installed with or without narray support. Please install
    narray before and reinstall #{s.name} if it is missing.

    #{s.name} is also now compatible with NMatrix. Please install nmatrix before
    installing #{s.name}.
  }

  s.add_development_dependency 'rake-compiler', '~> 1.2'
  s.add_development_dependency 'rake', '~> 13.0'
  s.add_development_dependency 'test-unit', '~> 3.0'
  s.add_development_dependency 'bundler', '~> 2.0'
end
