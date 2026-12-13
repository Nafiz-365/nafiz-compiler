"use client";

import Link from "next/link";
import { usePathname } from "next/navigation";

export default function Navbar() {
    const pathname = usePathname();

    return (
        <header className="site-nav">
            <div className="nav-inner">
                <Link href="/" className="nav-brand">
                    <span className="brand-name">Mini Compiler</span>
                    <span className="brand-ext">.nkt</span>
                </Link>

                <nav className="nav-links" aria-label="Main navigation">
                    <Link
                        href="/"
                        className={`nav-link ${pathname === "/" ? "active" : ""}`}
                    >
                        Home
                    </Link>
                    <Link
                        href="/docs"
                        className={`nav-link ${pathname === "/docs" ? "active" : ""}`}
                    >
                        Documentation
                    </Link>
                    <Link
                        href="/playground"
                        className={`nav-link nav-cta ${
                            pathname === "/playground" ? "active" : ""
                        }`}
                    >
                        Playground
                    </Link>
                </nav>
            </div>
        </header>
    );
}
